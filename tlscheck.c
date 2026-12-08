/*
 * tlscheck - connect to TLS servers, time DNS / TCP / TLS, and decide for
 * ourselves whether to trust the certificate chain the server sent.
 *
 * usage: tlscheck [-4 | -6] [-n trials] host[:port] ...
 *
 * exit status: 0 every target passed all four checks
 *              2 some target failed a check
 *              1 usage error or a target that could not be reached (1 wins)
 */
#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <openssl/asn1.h>
#include <openssl/err.h>
#include <openssl/objects.h>
#include <openssl/opensslv.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#define IO_TIMEOUT_SEC 15

struct target {
    char host[256];
    char port[8];
};

struct check {
    int ok;
    char msg[512];
};

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static void usage(const char *prog)
{
    fprintf(stderr, "usage: %s [-4 | -6] [-n trials] host[:port] ...\n", prog);
}

/* ---------- target parsing ---------- */

static int parse_target(const char *arg, struct target *t, const char **why)
{
    const char *host_start, *host_end, *port = NULL;
    size_t hlen;

    if (arg[0] == '[') { /* [v6-literal]:port */
        const char *close = strchr(arg, ']');
        if (!close) { *why = "missing ']'"; return -1; }
        host_start = arg + 1;
        host_end = close;
        if (close[1] == ':') port = close + 2;
        else if (close[1] != '\0') { *why = "unexpected text after ']'"; return -1; }
    } else {
        const char *colon = strchr(arg, ':');
        host_start = arg;
        if (colon) {
            if (strchr(colon + 1, ':')) {
                *why = "IPv6 literals must be written [addr]:port";
                return -1;
            }
            host_end = colon;
            port = colon + 1;
        } else {
            host_end = arg + strlen(arg);
        }
    }

    hlen = (size_t)(host_end - host_start);
    if (hlen == 0) { *why = "empty host name"; return -1; }
    if (hlen >= sizeof t->host) { *why = "host name too long"; return -1; }
    memcpy(t->host, host_start, hlen);
    t->host[hlen] = '\0';
    for (size_t i = 0; i < hlen; i++) {
        unsigned char c = (unsigned char)t->host[i];
        if (isspace(c) || c == '/' || c == '@') { *why = "invalid character in host name"; return -1; }
    }

    if (port == NULL) {
        strcpy(t->port, "443");
    } else {
        char *end;
        long p;
        if (*port == '\0') { *why = "empty port"; return -1; }
        errno = 0;
        p = strtol(port, &end, 10);
        if (*end != '\0' || errno || p < 1 || p > 65535) { *why = "port must be 1-65535"; return -1; }
        snprintf(t->port, sizeof t->port, "%ld", p);
    }
    return 0;
}

/* ---------- small helpers ---------- */

static void sockaddr_str(const struct sockaddr *sa, char *buf, size_t len)
{
    char ip[INET6_ADDRSTRLEN] = "?";
    unsigned port = 0;

    if (sa->sa_family == AF_INET) {
        const struct sockaddr_in *a = (const struct sockaddr_in *)sa;
        inet_ntop(AF_INET, &a->sin_addr, ip, sizeof ip);
        port = ntohs(a->sin_port);
        snprintf(buf, len, "%s:%u", ip, port);
    } else if (sa->sa_family == AF_INET6) {
        const struct sockaddr_in6 *a = (const struct sockaddr_in6 *)sa;
        inet_ntop(AF_INET6, &a->sin6_addr, ip, sizeof ip);
        port = ntohs(a->sin6_port);
        snprintf(buf, len, "[%s]:%u", ip, port);
    } else {
        snprintf(buf, len, "?");
    }
}

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void min_median(double *v, int n, double *mn, double *med)
{
    qsort(v, (size_t)n, sizeof *v, cmp_double);
    *mn = v[0];
    *med = (n % 2) ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.0;
}

static char *name_oneline(X509_NAME *n)
{
    return X509_NAME_oneline(n, NULL, 0); /* free with OPENSSL_free */
}

static const char *group_name(SSL *ssl)
{
#if OPENSSL_VERSION_NUMBER >= 0x30200000L
    const char *n = SSL_get0_group_name(ssl);
    if (n) return n;
#endif
    int nid = SSL_get_negotiated_group(ssl);
    if (nid <= 0 || (nid & TLSEXT_nid_unknown)) return "none";
    switch (nid) {
    case NID_X9_62_prime256v1: return "secp256r1";
    case NID_secp384r1: return "secp384r1";
    case NID_secp521r1: return "secp521r1";
    default: return OBJ_nid2sn(nid) ? OBJ_nid2sn(nid) : "unknown";
    }
}

/* Days from now until t (negative if t is in the past). */
static int days_until(const ASN1_TIME *t)
{
    int day = 0, sec = 0;
    if (!ASN1_TIME_diff(&day, &sec, NULL, t)) return 0;
    return day;
}

static int days_between(const ASN1_TIME *a, const ASN1_TIME *b)
{
    int day = 0, sec = 0;
    if (!ASN1_TIME_diff(&day, &sec, a, b)) return 0;
    return day;
}

/* ---------- name matching ---------- */

static int label_count_ok(const char *s) { return s[0] != '\0' && s[0] != '.'; }

/*
 * pattern matches host?  A '*' is only allowed as the entire leftmost label
 * and matches exactly one non-empty label.  *.com style patterns are refused.
 */
static int name_matches(const char *pattern, const char *host)
{
    if (pattern[0] == '*') {
        const char *rest = pattern + 1;
        const char *dot;
        if (rest[0] != '.' || strchr(rest, '*') || strchr(rest + 1, '.') == NULL) return 0;
        dot = strchr(host, '.');
        if (!dot || dot == host) return 0; /* need a non-empty leftmost label */
        return label_count_ok(rest + 1) && strcasecmp(dot, rest) == 0;
    }
    if (strchr(pattern, '*')) return 0;
    return strcasecmp(pattern, host) == 0;
}

/* Collect DNS SANs of a certificate into a malloc'ed array. */
static int get_dns_names(X509 *cert, char ***out)
{
    GENERAL_NAMES *gens = X509_get_ext_d2i(cert, NID_subject_alt_name, NULL, NULL);
    int n = 0, cap = 0;
    char **names = NULL;

    *out = NULL;
    if (!gens) return 0;
    for (int i = 0; i < sk_GENERAL_NAME_num(gens); i++) {
        const GENERAL_NAME *g = sk_GENERAL_NAME_value(gens, i);
        const unsigned char *data;
        int len;
        char *copy;

        if (g->type != GEN_DNS) continue;
        data = ASN1_STRING_get0_data(g->d.dNSName);
        len = ASN1_STRING_length(g->d.dNSName);
        if (memchr(data, '\0', (size_t)len)) continue; /* embedded NUL trick */
        if (n == cap) {
            cap = cap ? cap * 2 : 8;
            names = realloc(names, (size_t)cap * sizeof *names);
            if (!names) exit(1);
        }
        copy = malloc((size_t)len + 1);
        if (!copy) exit(1);
        memcpy(copy, data, (size_t)len);
        copy[len] = '\0';
        names[n++] = copy;
    }
    GENERAL_NAMES_free(gens);
    *out = names;
    return n;
}

/* ---------- the four checks ---------- */

static void check_dates(STACK_OF(X509) *chain, struct check *c)
{
    int n = sk_X509_num(chain);
    c->ok = 1;
    for (int i = 0; i < n; i++) {
        X509 *x = sk_X509_value(chain, i);
        const ASN1_TIME *nb = X509_get0_notBefore(x), *na = X509_get0_notAfter(x);
        int d;
        if (X509_cmp_current_time(nb) > 0 || X509_cmp_current_time(na) < 0) {
            c->ok = 0;
            if (X509_cmp_current_time(na) < 0) {
                d = -days_until(na);
                snprintf(c->msg, sizeof c->msg, "chain %d expired %d days ago", i, d);
            } else {
                d = days_until(nb);
                snprintf(c->msg, sizeof c->msg, "chain %d is not valid for another %d days", i, d);
            }
            return;
        }
    }
    snprintf(c->msg, sizeof c->msg, "%d certificate%s, all within their validity period", n, n == 1 ? "" : "s");
}

static void check_name(X509 *leaf, const char *host, struct check *c)
{
    char **names;
    int n = get_dns_names(leaf, &names);
    char h[256];
    size_t hl = strlen(host);

    snprintf(h, sizeof h, "%s", host);
    if (hl > 0 && h[hl - 1] == '.') h[hl - 1] = '\0';

    c->ok = 0;
    if (n == 0) {
        snprintf(c->msg, sizeof c->msg, "leaf certificate has no DNS names");
    } else {
        snprintf(c->msg, sizeof c->msg, "%s matches none of the leaf's DNS names", host);
        for (int i = 0; i < n; i++) {
            if (name_matches(names[i], h)) {
                c->ok = 1;
                snprintf(c->msg, sizeof c->msg, "%s matches %s", host, names[i]);
                break;
            }
        }
    }
    for (int i = 0; i < n; i++) free(names[i]);
    free(names);
}

static void check_links(STACK_OF(X509) *chain, struct check *c)
{
    int n = sk_X509_num(chain);
    c->ok = 1;
    for (int i = 0; i + 1 < n; i++) {
        X509 *x = sk_X509_value(chain, i), *up = sk_X509_value(chain, i + 1);
        EVP_PKEY *key;
        if (X509_NAME_cmp(X509_get_issuer_name(x), X509_get_subject_name(up)) != 0) {
            c->ok = 0;
            snprintf(c->msg, sizeof c->msg, "chain %d's issuer is not chain %d's subject", i, i + 1);
            return;
        }
        key = X509_get0_pubkey(up);
        if (!key || X509_verify(x, key) != 1) {
            c->ok = 0;
            snprintf(c->msg, sizeof c->msg, "chain %d's signature does not verify with chain %d's key", i, i + 1);
            ERR_clear_error();
            return;
        }
    }
    if (n == 1) snprintf(c->msg, sizeof c->msg, "1 certificate, no links to check");
    else snprintf(c->msg, sizeof c->msg, "%d certificates, every signature checks", n);
}

static void check_root(STACK_OF(X509) *chain, X509_STORE *store, struct check *c)
{
    int n = sk_X509_num(chain);
    X509_STORE_CTX *ctx = X509_STORE_CTX_new();

    c->ok = 0;
    snprintf(c->msg, sizeof c->msg, "no certificate in the chain is signed by a root in the trust store");
    if (!ctx) return;
    for (int i = 0; i < n && !c->ok; i++) {
        X509 *x = sk_X509_value(chain, i), *issuer = NULL;
        if (!X509_STORE_CTX_init(ctx, store, x, NULL)) continue;
        if (X509_STORE_CTX_get1_issuer(&issuer, ctx, x) == 1 && issuer) {
            EVP_PKEY *key = X509_get0_pubkey(issuer);
            if (key && X509_verify(x, key) == 1) {
                char *s = name_oneline(X509_get_subject_name(issuer));
                c->ok = 1;
                snprintf(c->msg, sizeof c->msg, "chain %d is signed by %s", i, s ? s : "?");
                OPENSSL_free(s);
            }
            X509_free(issuer);
        }
        X509_STORE_CTX_cleanup(ctx);
        ERR_clear_error();
    }
    X509_STORE_CTX_free(ctx);
}

static void print_check(const char *label, const struct check *c)
{
    printf("  %-9s %-5s %s\n", label, c->ok ? "ok" : "FAIL", c->msg);
}

/* ---------- certificate report ---------- */

static void print_certificate(const struct target *t, STACK_OF(X509) *chain,
                              long verify_result, X509_STORE *store, int *failed)
{
    int n = sk_X509_num(chain);
    X509 *leaf = sk_X509_value(chain, 0);
    char **names;
    int nnames = get_dns_names(leaf, &names);
    struct check dates, name, links, root;

    printf("  names    ");
    if (nnames == 0) printf(" (none)");
    for (int i = 0; i < nnames; i++) printf("%s %s", i ? "," : "", names[i]);
    printf("\n");
    for (int i = 0; i < nnames; i++) free(names[i]);
    free(names);

    printf("  valid     %d days, %d left\n",
           days_between(X509_get0_notBefore(leaf), X509_get0_notAfter(leaf)),
           days_until(X509_get0_notAfter(leaf)));

    for (int i = 0; i < n; i++) {
        X509 *x = sk_X509_value(chain, i);
        char *s = name_oneline(X509_get_subject_name(x));
        char *iss = name_oneline(X509_get_issuer_name(x));
        printf("  chain %d   s: %s\n            i: %s\n", i, s ? s : "?", iss ? iss : "?");
        OPENSSL_free(s);
        OPENSSL_free(iss);
    }

    check_dates(chain, &dates);
    check_name(leaf, t->host, &name);
    check_links(chain, &links);
    check_root(chain, store, &root);
    print_check("dates", &dates);
    print_check("name", &name);
    print_check("links", &links);
    print_check("root", &root);

    if (verify_result == X509_V_OK) printf("  openssl   ok\n");
    else printf("  openssl   %s\n", X509_verify_cert_error_string(verify_result));

    *failed = !(dates.ok && name.ok && links.ok && root.ok);
    printf("  result    %s\n", *failed ? "FAIL" : "PASS");
}

/* ---------- one target ---------- */

/* returns 0 on success, 1 if unreachable; sets *check_failed */
static int run_target(const struct target *t, int family, int trials,
                      SSL_CTX *ctx, X509_STORE *store, int *check_failed)
{
    double *conn = calloc((size_t)trials, sizeof *conn);
    double *hs = calloc((size_t)trials, sizeof *hs);
    int nok = 0, unreachable = 0;
    STACK_OF(X509) *chain = NULL;
    long verify_result = X509_V_OK;

    if (!conn || !hs) exit(1);
    *check_failed = 0;

    for (int trial = 1; trial <= trials; trial++) {
        struct addrinfo hints, *res = NULL;
        char remote[128], local[128];
        struct sockaddr_storage ls;
        socklen_t lslen = sizeof ls;
        struct timeval tv = { IO_TIMEOUT_SEC, 0 };
        double t0, t1, t2, t3;
        int fd = -1, gai;
        SSL *ssl = NULL;

        printf("%s  trial %d\n", t->host, trial);
        fflush(stdout);

        memset(&hints, 0, sizeof hints);
        hints.ai_family = family;
        hints.ai_socktype = SOCK_STREAM;

        /* 1. DNS */
        t0 = now_ms();
        gai = getaddrinfo(t->host, t->port, &hints, &res);
        t1 = now_ms();
        if (gai != 0 || !res) {
            printf("  dns       FAIL  %s\n", gai ? gai_strerror(gai) : "no address");
            unreachable = 1;
            continue;
        }
        sockaddr_str(res->ai_addr, remote, sizeof remote);
        printf("  dns      %7.1f ms  %s -> %s (%s)\n", t1 - t0, t->host, remote,
               res->ai_family == AF_INET6 ? "IPv6" : "IPv4");

        /* 2. TCP connect */
        fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
        if (fd < 0) {
            printf("  connect   FAIL  socket: %s\n", strerror(errno));
            unreachable = 1;
            freeaddrinfo(res);
            continue;
        }
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
        t2 = now_ms();
        if (connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
            printf("  connect   FAIL  %s -> %s\n", strerror(errno), remote);
            unreachable = 1;
            close(fd);
            freeaddrinfo(res);
            continue;
        }
        t3 = now_ms();
        if (getsockname(fd, (struct sockaddr *)&ls, &lslen) == 0)
            sockaddr_str((struct sockaddr *)&ls, local, sizeof local);
        else
            snprintf(local, sizeof local, "?");
        printf("  connect  %7.1f ms  %s -> %s\n", t3 - t2, local, remote);
        conn[nok] = t3 - t2;
        freeaddrinfo(res);

        /* 3. TLS handshake */
        ssl = SSL_new(ctx);
        if (!ssl) { close(fd); unreachable = 1; continue; }
        SSL_set_fd(ssl, fd);
        {
            struct in6_addr tmp;
            int is_ip = inet_pton(AF_INET, t->host, &tmp) == 1 || inet_pton(AF_INET6, t->host, &tmp) == 1;
            if (!is_ip) SSL_set_tlsext_host_name(ssl, t->host); /* SNI */
            SSL_set1_host(ssl, t->host); /* only for OpenSSL's own verdict */
        }
        t2 = now_ms();
        if (SSL_connect(ssl) != 1) {
            unsigned long e = ERR_peek_last_error();
            printf("  handshake FAIL  %s\n", e ? ERR_reason_error_string(e) : "connection closed");
            ERR_clear_error();
            unreachable = 1;
            SSL_free(ssl);
            close(fd);
            continue;
        }
        t3 = now_ms();
        hs[nok] = t3 - t2;
        printf("  handshake%7.1f ms  %s %s %s\n", t3 - t2, SSL_get_version(ssl),
               SSL_get_cipher_name(ssl), group_name(ssl));

        /* keep the certificate data of the latest good trial */
        if (chain) sk_X509_pop_free(chain, X509_free);
        chain = SSL_get_peer_cert_chain(ssl) ? X509_chain_up_ref(SSL_get_peer_cert_chain(ssl)) : NULL;
        verify_result = SSL_get_verify_result(ssl);
        nok++;

        /* 4. close; no request is ever sent */
        SSL_shutdown(ssl);
        SSL_free(ssl);
        close(fd);
    }

    if (nok == 0 || !chain || sk_X509_num(chain) == 0) {
        printf("%s  no successful trial, nothing to check\n", t->host);
        unreachable = 1;
    } else {
        double cmin, cmed, hmin, hmed;
        print_certificate(t, chain, verify_result, store, check_failed);
        min_median(conn, nok, &cmin, &cmed);
        min_median(hs, nok, &hmin, &hmed);
        printf("%s  connect min %.1f ms, median %.1f ms; handshake min %.1f ms, median %.1f ms\n",
               t->host, cmin, cmed, hmin, hmed);
    }

    if (chain) sk_X509_pop_free(chain, X509_free);
    free(conn);
    free(hs);
    return unreachable;
}

int main(int argc, char **argv)
{
    int family = AF_UNSPEC, trials = 1, opt;
    int any_unreachable = 0, any_failed = 0;
    SSL_CTX *ctx;
    X509_STORE *store;

    while ((opt = getopt(argc, argv, "46n:")) != -1) {
        switch (opt) {
        case '4':
            if (family == AF_INET6) { fprintf(stderr, "%s: -4 and -6 cannot be combined\n", argv[0]); return 1; }
            family = AF_INET;
            break;
        case '6':
            if (family == AF_INET) { fprintf(stderr, "%s: -4 and -6 cannot be combined\n", argv[0]); return 1; }
            family = AF_INET6;
            break;
        case 'n': {
            char *end;
            long v;
            errno = 0;
            v = strtol(optarg, &end, 10);
            if (*optarg == '\0' || *end != '\0' || errno || v < 1 || v > 1000) {
                fprintf(stderr, "%s: -n needs a number of trials from 1 to 1000, got '%s'\n", argv[0], optarg);
                return 1;
            }
            trials = (int)v;
            break;
        }
        default:
            usage(argv[0]);
            return 1;
        }
    }
    if (optind >= argc) {
        usage(argv[0]);
        return 1;
    }

    /* validate every target before doing any network work */
    int ntargets = argc - optind;
    struct target *targets = calloc((size_t)ntargets, sizeof *targets);
    if (!targets) return 1;
    for (int i = 0; i < ntargets; i++) {
        const char *why = "";
        if (parse_target(argv[optind + i], &targets[i], &why) != 0) {
            fprintf(stderr, "%s: bad target '%s': %s\n", argv[0], argv[optind + i], why);
            return 1;
        }
    }

    signal(SIGPIPE, SIG_IGN);

    ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) { ERR_print_errors_fp(stderr); return 1; }
    SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, NULL); /* we do our own checks */
    SSL_CTX_set_default_verify_paths(ctx);          /* only for OpenSSL's verdict */

    store = X509_STORE_new();
    if (!store || !X509_STORE_set_default_paths(store)) { ERR_print_errors_fp(stderr); return 1; }

    for (int i = 0; i < ntargets; i++) {
        int failed = 0;
        if (i > 0) printf("\n");
        if (run_target(&targets[i], family, trials, ctx, store, &failed)) any_unreachable = 1;
        if (failed) any_failed = 1;
    }

    X509_STORE_free(store);
    SSL_CTX_free(ctx);
    free(targets);
    return any_unreachable ? 1 : any_failed ? 2 : 0;
}
