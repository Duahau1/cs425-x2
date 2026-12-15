# Project Report

**Name:** Van Nguyen

**Class:** CS425

**Project Name:** X2 - Final Alternative: Anatomy of a Secure Connection

---

## Task 3 - Predictions

### 1. TLS 1.3 round trips and the Japan handshake

According to chapter 8.6 specifically in Figure 8.26 TLS 1.3 Handshake of the textbook, for TLS 1.3 the standard full handshake takes 1 RTT where we have the following steps:

- ClientHello (0.5 RTT): Sends supported cipher suites, nonce, and preemptive Diffie-Hellman (DH) public key shares.
- ServerHello + Finished (0.5 RTT): Server derives the Master Secret using the client's public DH share, then replies with its own public DH share, Certificate, and Finished message. (1 RTT complete)

The connect time also takes roughly 1RTT due to TCP 3 way handshake according to chapter 3.5 from the textbook.

Therefore, my assumption is they should be the same in the ideal case. However, in reality I know that there are going to be delays and retransmission happening due to multiple network factors so they would be different but I think the difference will not significant.

### 2. Autonomous systems from Onyx to Japan

My guess for this question is 4. Below are the list of possible AS:

- Boise State's onyx network
- A commercial ISP that connect Boise State to the internet
- Japan's research network, I looked up the `ftp.jaist.ac.jp` and it showed me that the jaist stands for Japan Advanced Institute of Science and Technology which is part of National Institute of Informatics
- Japan Advanced Institute of Science and Technology's own AS

### 3. Which badssl.com hosts fail, and which checks

| Host                        | Fails? | Check(s) predicted to fail | Reasoning                                                                                             |
| :-------------------------- | :----: | :------------------------- | :---------------------------------------------------------------------------------------------------- |
| `expired.badssl.com`        |  Yes   | Dates                      | The leaf certificate has expired.                                                                     |
| `wrong.host.badssl.com`     |  Yes   | Name                       | The hostname does not match any DNS names in the Subject Alternative Names.                           |
| `self-signed.badssl.com`    |  Yes   | Root                       | The leaf certificate is self-issued and is not signed by a trusted root in the system store.          |
| `untrusted-root.badssl.com` |  Yes   | Root                       | The root CA is not in the system's trust store.                                                       |
| `revoked.badssl.com`        |   No   | None                       | Based on the name, the certificate is revoked, which should not affect any of the checks listed here. |

### 4. Laptop link rate vs. the 13 MB Utah download

I predict that the 13 MB download throughput from Utah (mirrors.xmission.com) to my laptop will run slower than the link's reported PHY rate —achieving roughly 50% of the link rate on Wi-Fi.

Below are a few reasons that could affect the actual download:

- Every byte crosses the Wifi-link so the transmit rate is the upper limit. Real Wi-Fi gives TCP roughly 50–70% of its PHY rate, because of 802.11 overhead
- Rate limiting due to my internet plan
- TCP Congestion Control & RTT Bottlenecks

### 5. Same certificate chain from all three vantage points?

I believed that `www.boisestate.edu` will hand the exact same certificate chain to all three vantage points.

In section 8.3 from the textbook where it talked about uniform identity & TLS Configuration a single domain which is `www.boisestate.edu`'s identity relies on a unified X.509 server certificate issued by a public CA to authenticate the domain name across all edge nodes.

---

## Task 4 - Measure

| Vantage point | Commit  | Run date (UTC)       | Run time (s) |
| :------------ | :------ | :------------------- | :----------- |
| Laptop        | e4c8b93 | 2026-12-09T00:45:53Z | 89           |
| Onyx          | e4c8b93 | 2026-12-09T00:47:51Z | 125          |
| Codespace     | 4a86d91 | 2026-12-09T00:51:38Z | 39           |

## Task 5 - Analysis

### Looking back - Chapters 1 through 4

#### 1. Encapsulation

`Packages.gz` from `mirrors.xmission.com`, 13,335,627 bytes, TLS 1.3 `TLS_AES_256_GCM_SHA384`. Laptop link: Wi-Fi. The network layer is IPv4 (20 B header, no options). Assumptions: MSS 1,460 bytes, 12 bytes of TCP options, and no inter-frame gap counted. The 802.11 frame leaves out the optional QoS, HT, LLC/SNAP and CCMP (WPA2/WPA3 encryption) fields, and its PHY preamble is not counted (it is sent at a slow rate and is an air-time cost, not frame bytes). The Ethernet frame counts the 8 B preamble and start-of-frame delimiter, because figure 6.20 shows them as part of the frame.

- From section 1.5, each layer wraps the data passed down from the layer above with its own header (and sometimes a trailer). From section 8.6.1, TLS wraps the file bytes into records, and TCP carries those records as a byte stream in its Data field. The MSS is 1,460 bytes and the TCP options use 12 bytes, so each full segment carries 1,460 − 12 = 1,448 bytes of TLS data.
- The IPv4 packet is 20 + 32 + 1,448 = 1,500 bytes, which is exactly the MTU, because section 3.5 says that Ethernet and PPP link-layer protocols have an MTU of 1,500 bytes.
- A full TLS record is 5 B header + 16,384 B of file + 1 B content type + 16 B GCM tag = 16,406 B. That is larger than one segment, so a record spans about 11 segments (16,406 / 1,448 = 11.33). Most full segments hold only encrypted file bytes (1,448 B), and the 22 B of TLS overhead falls inside only some of them. Averaged over a record, the file share of the 1,448 B is 1,448 × 16,384 / 16,406 = 1,446.06 bytes, which is the file size used in the fractions below.

**Drawing 1 - the link my laptop used (Wi-Fi, 802.11 frame)**
Based on figure 7.26 (802.11 frame format) in section 7.3 of the textbook, Address 4 is used only in ad hoc mode (without an AP) and not in infrastructure networks so in our case we don't need to account for Address 4.

```
+---------------------------------------------------------------------+
| 802.11 MAC header  24 B (FC 2B, Duration 2B, Addr1-3 18B, Seq 2B)   |
| +-----------------------------------------------------------------+ |
| | IPv4 header 20 B                                                | |
| | +-------------------------------------------------------------+ | |
| | | TCP header 20 B + options 12 B = 32 B                       | | |
| | | +---------------------------------------------------------+ | | |
| | | | TLS record bytes in this segment: 1,448 B               | | | |
| | | |   TLS header 5 B (once per 16,384 B record)             | | | |
| | | |   encrypted file bytes                                  | | | |
| | | |   content type 1 B + GCM tag 16 B (once per record)     | | | |
| | | |   average file bytes per segment = 1,446.06 B           | | | |
| | | +---------------------------------------------------------+ | | |
| | +-------------------------------------------------------------+ | |
| +-----------------------------------------------------------------+ |
| FCS (CRC-32)        4 B                                             |
+---------------------------------------------------------------------+
```

Total frame = 24 + 1,500 + 4 = 1,528 B.

Fraction of the bytes on the link that is the file: 1,446.06 / 1,528 = **94.6%**

**Drawing 2 - the other link (Ethernet frame, since my laptop used Wi-Fi)**

Based on figure 6.20 (Ethernet Frame Structure) from section 6.4, below is the header stack. The TLS record layout is the same as in Drawing 1:

```
+---------------------------------------------------------------------+
| Preamble 7 B + SFD 1 B = 8 B                                        |
| Dest MAC 6 B | Src MAC 6 B | Type 2 B (0x0800 = IPv4)               |
| +-----------------------------------------------------------------+ |
| | IPv4 20 B | TCP 32 B | TLS record bytes 1,448 B (file 1,446.06) | |
| +-----------------------------------------------------------------+ |
| CRC 4 B                                                             |
+---------------------------------------------------------------------+
```

Total frame = 8 + 14 + 1,500 + 4 = 1,526 B.

Fraction of the bytes on the link that is the file: 1,446.06 / 1,526 = **94.8%**

#### 2. Counting round trips

The minimum `connect` time from `tlscheck` is used as the RTT: **54.6 ms
for Utah** and **179.2 ms for Japan**.

The `curl` values are cumulative, so the individual phases are:

- DNS lookup = `namelookup`
- TCP handshake = `connect - namelookup`
- TLS handshake = `appconnect - connect`
- Wait for the first response byte = `starttransfer - appconnect`
- File transfer = `total - starttransfer`

| Mirror | Trial | DNS ms (RTT) |   TCP ms (RTT) |   TLS ms (RTT) |    Wait ms (RTT) | To first byte ms (RTT) |  Transfer ms (RTT) |      Total ms (RTT) |
| :----- | ----: | -----------: | -------------: | -------------: | ---------------: | ---------------------: | -----------------: | ------------------: |
| Utah   |     1 | 2.345 (0.04) |  58.615 (1.07) |  71.854 (1.32) |    54.908 (1.01) |         187.722 (3.44) |    762.031 (13.96) |     949.753 (17.39) |
| Utah   |     2 | 1.846 (0.03) |  56.828 (1.04) |  64.169 (1.18) |    59.140 (1.08) |         181.983 (3.33) |    743.326 (13.61) |     925.309 (16.95) |
| Japan  |     1 | 1.578 (0.01) | 186.702 (1.04) | 409.191 (2.28) |   202.302 (1.13) |         799.773 (4.46) |  7,830.592 (43.70) |   8,630.365 (48.16) |
| Japan  |     2 | 2.043 (0.01) | 174.959 (0.98) | 390.639 (2.18) | 1,225.574 (6.84) |      1,793.215 (10.01) | 16,927.465 (94.46) | 18,720.680 (104.47) |

According to section 2.2 in the textbook, for a non-persistent HTTP connection, it needs **2 RTT** to the first byte: 1 RTT for the TCP handshake and 1 RTT for the request and the first response byte. And we have known from section 8.6 that HTTPS adds the TLS 1.3 handshake, 1 more RTT, so the expected total is **3 RTT**.

- Utah took **3.33 to 3.44 RTT**, as expected. DNS was about 0 RTT because the name was cached.
- Japan trial 1 took **4.46 RTT**. Its TLS phase took 2 RTT instead of 1 because of the HelloRetryRequest ( this as hinted as part of the question will be addressed more closely in question 11).
- Japan trial 2 took 10.01 RTT. Its wait for the first byte was 6.84 RTT, which is a slow server reply, not extra round trips of the protocol.
- The transfer itself adds 13.6 to 14.0 RTT from Utah and 43.7 to 94.5 RTT from Japan.

  | Tool                      | TLS handshake |  RTT |
  | :------------------------ | ------------: | ---: |
  | `tlscheck` (minimum of 5) |      372.1 ms | 2.08 |
  | curl, trial 1             |      409.2 ms | 2.28 |
  | curl, trial 2             |      390.6 ms | 2.18 |

They differ by only 37.1 ms and 18.5 ms (0.21 and 0.10 RTT), not by a round trip. Both clients get a HelloRetryRequest from JAIST, so both take about 2 RTT.

### Chapter 5 - The network layer, control plane

#### 3. Who owns your addresses

In order to tell which vantage points are behind a NAT, we can compare the interface address, which is the address the machine itself has, and the public address. Section 4.3.4 of the textbook says the NAT replaces the host's private source IP address and source port with the router's own public WAN IP address. So if the interface address and the public address are different, that vantage point is behind a NAT.

| Vantage point | Interface and prefix (header)                   | Public address | AS      | AS name (RIPEstat)              | Announced prefix | Behind NAT? |
| :------------ | :---------------------------------------------- | :------------- | :------ | :------------------------------ | :--------------- | :---------- |
| Laptop        | en0 192.168.12.235/24 (netmask 0xffffff00 = 24) | 172.56.148.69  | AS21928 | T-Mobile USA                    | 172.56.148.0/23  | Yes         |
| Onyx          | eno12399np0 132.178.227.11/25                   | 132.178.227.11 | AS46662 | BSU-AS - Boise State University | 132.178.0.0/16   | No          |
| Codespace     | eth0 10.0.0.25/16                               | 4.155.74.49    | AS8075  | Microsoft Corporation           | 4.144.0.0/12     | Yes         |

**Interface prefix vs. announced prefix**

| Vantage point | Interface prefix | Local knowledge and routing protocol                                                                           | Announced prefix | Global knowledge and routing protocol                                |
| :------------ | :--------------- | :------------------------------------------------------------------------------------------------------------- | :--------------- | :------------------------------------------------------------------- |
| Laptop        | 192.168.12.0/24  | Laptop, Wi-Fi gateway, and local routers through connected/local routes; private and not advertised by BGP.    | 172.56.148.0/23  | Internet routers, advertised globally by AS21928 using BGP.          |
| Onyx          | 132.178.227.0/25 | Onyx and Boise State internal routers through connected routes and an interior gateway protocol (IGP).         | 132.178.0.0/16   | Internet routers, advertised globally by AS46662 using BGP.          |
| Codespace     | 10.0.0.0/16      | Codespace and Azure virtual-network routers through cloud/internal routing; private and not advertised by BGP. | 4.144.0.0/12     | Internet routers, advertised globally by Microsoft AS8075 using BGP. |

- **Interface prefix:** an **intra-AS** routing protocol (an IGP such as OSPF, section 5.3) spreads it inside the AS. The private prefixes (192.168/16, 10/8) are never sent outside.
- **Announced prefix:** the **inter-AS** routing protocol, **BGP** (section 5.4), carries it. eBGP sends it to neighbor ASes, and iBGP spreads it inside each AS. The AS announces one aggregate, not each subnet.

#### 4. The AS path

**Onyx → Utah (`mirrors.xmission.com`)**

| Hop | Address        | AS      | AS name         | Best ms | Crosses AS? |
| --: | :------------- | :------ | :-------------- | ------: | :---------- |
|   1 | 132.178.227.1  | AS46662 | Boise State     |     0.6 |             |
|   2 | (no reply)     |         |                 |         |             |
|   3 | 132.178.1.147  | AS46662 | Boise State     |     0.7 |             |
|   4 | 132.178.1.98   | AS46662 | Boise State     |     1.1 |             |
|   5 | 209.249.232.13 | AS6461  | Zayo            |    11.1 | **Yes**     |
| 6-9 | (no reply)     |         |                 |         |             |
|  10 | 4.69.220.109   | AS3356  | Level 3 (Lumen) |    27.5 | **Yes**     |
|  11 | 4.35.168.186   | AS3356  | Level 3 (Lumen) |    53.5 |             |
|  12 | 166.70.1.2     | AS6315  | XMission        |    53.5 | **Yes**     |
|  13 | 198.60.22.13   | AS6315  | XMission        |    41.8 |             |

**Onyx → Japan (`ftp.jaist.ac.jp`)**

| Hop | Address                  | AS                     | AS name                               | Best ms | Crosses AS? |
| --: | :----------------------- | :--------------------- | :------------------------------------ | ------: | :---------- |
|   1 | 132.178.227.1            | AS46662                | Boise State                           |     0.5 |             |
|   2 | (no reply)               |                        |                                       |         |             |
|   3 | 132.178.1.147            | AS46662                | Boise State                           |     0.6 |             |
|   4 | 132.178.1.102            | AS46662                | Boise State                           |     0.9 |             |
|   5 | 74.118.19.33             | AS46435 (RIPEstat)     | IRON, Idaho Regional Optical Network  |     1.1 | **Yes**     |
|   6 | 74.118.19.130            | AS46435 (RIPEstat)     | IRON                                  |     8.6 |             |
|   7 | 64.57.28.206             | AS11537 (RIPEstat)     | Internet2                             |    11.7 | **Yes**     |
|   8 | 163.253.1.157            | AS11537 (RIPEstat)     | Internet2 (`core1.seat`, Seattle)     |    26.6 |             |
|   9 | 163.253.2.55 / .51 / .53 | AS11537 (RIPEstat)     | Internet2                             |    27.2 |             |
|  10 | 203.181.248.142          | AS7660 (`mtr`: AS2907) | APAN-JP (`tyo-...jp.apan.net`, Tokyo) |   122.2 | **Yes**     |
|  11 | 203.178.136.157          | AS2500                 | WIDE Project                          |   122.2 | **Yes**     |
|  12 | 203.178.136.116          | AS2500                 | WIDE Project                          |   122.3 |             |
|  13 | 203.178.136.242          | AS2500                 | WIDE Project                          |   130.5 |             |
|  14 | 203.178.138.171          | AS2500                 | WIDE Project                          |   132.2 |             |
|  15 | 150.65.7.130             | AS17932                | JAIST                                 |   132.2 | **Yes**     |

My earlier prediction in Task 3 was **4 ASes** for the Onyx-to-Japan path: Boise State, an
intermediate commercial/research network, Japan's research network, and
JAIST. After resolving the `AS???` MTR hops with RIPEstat. I used curl to ask RIPEstat's network-info endpoint about each hop's IP address. It is the same endpoint measure.sh uses in its "who owns" section , the route contains
**6 distinct ASes**: AS46662 (Boise State), AS46435 (IRON), AS11537
(Internet2), the APAN-JP transit AS (RIPEstat reports AS7660 while MTR labels
the hop AS2907), AS2500 (WIDE), and AS17932 (JAIST). Thus the prediction was
short by **2 ASes**. The raw MTR output alone identifies only four AS numbers
because several intermediate hops do not return AS information.

- Utah: AS46662 → AS6461 → AS3356 → AS6315
  hops 1 to 4 (Boise State), hop 5 (Zayo, only one hop seen), hops 10 to 11 (Level 3) and hops 12 to 13 (XMission).
- Japan: AS46662 → AS46435 → AS11537 → AS7660/AS2907 → AS2500 → AS17932
  hops 1 to 4 (Boise State), 5 to 6 (IRON), 7 to 9 (Internet2), 10 (APAN-JP), 11 to 14 (WIDE) and 15 (JAIST).
- At each border, BGP picked the next AS. Inside each AS, an IGP such as OSPF or IS-IS likely picked the routers according to section 5.3 and 5.4.

#### 5. Link state and distance vector by hand

**Link costs** (minimum connect time in ms, rounded half up)

| Link | Measured | Cost | Link | Measured | Cost | Link | Measured | Cost |
| :--- | -------: | ---: | :--- | -------: | ---: | :--- | -------: | ---: |
| L–U  |     54.6 |   55 | O–U  |     41.5 |   42 | C–U  |     30.7 |   31 |
| L–G  |    163.6 |  164 | O–G  |    145.6 |  146 | C–G  |    148.5 |  149 |
| L–J  |    179.2 |  179 | O–J  |    132.2 |  132 | C–J  |    106.5 |  107 |

```
         L                  O                  C
       / | \              / | \              / | \
   55 / 164 \ 179    42 / 146 \ 132    31 / 149 \ 107
     U   G   J          U   G   J          U   G   J
```

U, G and J are the same three nodes in each group. This is nine links in all.

There are no links between two vantage points or between two mirrors.

**Dijkstra from L** (section 5.2.1). Each cell is D(v), p(v). "(done)" means v is already in N'. Bold is the smallest D(v) not yet in N'; that node joins N' in the next step.

| Step  | N'          | O (D(O), p(O)) | C (D(C), p(C)) | U (D(U), p(U)) | G (D(G), p(G)) | J (D(J), p(J)) |
| :---- | :---------- | :------------- | :------------- | :------------- | :------------- | :------------- |
| **0** | L           | ∞              | ∞              | **55, L**      | 164, L         | 179, L         |
| **1** | L U         | 97, U          | **86, U**      | (done)         | 164, L         | 179, L         |
| **2** | L U C       | **97, U**      | (done)         | (done)         | 164, L         | 179, L         |
| **3** | L U C O     | (done)         | (done)         | (done)         | **164, L**     | 179, L         |
| **4** | L U C O G   | (done)         | (done)         | (done)         | (done)         | **179, L**     |
| **5** | L U C O G J | (done)         | (done)         | (done)         | (done)         | (done)         |

- Step 1: O = 55 + 42 = 97; C = 55 + 31 = 86.
- Step 2: through C, G = 86 + 149 = 235 > 164 and J = 86 + 107 = 193 > 179. No change.
- Step 3: through O, G = 97 + 146 = 243 > 164 and J = 97 + 132 = 229 > 179. No change.
- Result: L reaches U, C and O through U, and reaches G and J directly. The least-cost path L → O is L–U–O, cost 97.

**One round of distance vector at J** (section 5.2.2)

J's own link costs: c(J,L) = 179, c(J,O) = 132, c(J,C) = 107.

Vectors J receives (each neighbor knows only its own links):

| From | to L | to O | to C | to U | to G | to J |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| D_L  |    0 |    ∞ |    ∞ |   55 |  164 |  179 |
| D_O  |    ∞ |    0 |    ∞ |   42 |  146 |  132 |
| D_C  |    ∞ |    ∞ |    0 |   31 |  149 |  107 |

Bellman-Ford: D_J(y) = min over v in {L, O, C} of c(J,v) + D_v(y).

| y   | via L           | via O           | via C               | D_J(y) | Next hop |
| :-- | :-------------- | :-------------- | :------------------ | -----: | :------- |
| L   | 179 + 0 = 179   | 132 + ∞ = ∞     | 107 + ∞ = ∞         |    179 | L        |
| O   | 179 + ∞ = ∞     | 132 + 0 = 132   | 107 + ∞ = ∞         |    132 | O        |
| C   | 179 + ∞ = ∞     | 132 + ∞ = ∞     | 107 + 0 = 107       |    107 | C        |
| U   | 179 + 55 = 234  | 132 + 42 = 174  | 107 + 31 = **138**  |    138 | C        |
| G   | 179 + 164 = 343 | 132 + 146 = 278 | 107 + 149 = **256** |    256 | C        |
| J   | –               | –               | –                   |      0 | –        |

After one round, J learns new routes to U and G, both through C. Its costs to L, O and C stay the same, because no neighbor knows a path to another vantage point yet.

- The mirrors are hosts, not routers. A host does not forward datagrams that are not addressed to it.
- My "links" are not links. Each cost is a whole end-to-end path through many routers.
- The real path is picked by BGP between ASes: from T-Mobile (AS21928) toward the AS that announces 132.178.0.0/16 (AS46662). Policy decides first: local preference, then the shortest AS path, then hot potato (section 5.4.3). Inside each AS, OSPF picks the routers using link weights that the operator sets, not my RTTs.

#### 6. Near is not fast

| Vantage point | CDN connect min | CDN handshake min | Utah connect min | Utah handshake min | example.com addresses seen            |
| :------------ | --------------: | ----------------: | ---------------: | -----------------: | :------------------------------------ |
| Laptop        |         44.7 ms |           52.4 ms |          54.6 ms |            65.2 ms | 104.20.23.154 (5 of 5)                |
| Onyx          |         11.3 ms |           19.9 ms |          41.5 ms |            46.7 ms | 172.66.147.243 (3), 104.20.23.154 (2) |
| Codespace     |          5.0 ms |            9.8 ms |          30.7 ms |            34.9 ms | 172.66.147.243 (3), 104.20.23.154 (2) |

Salt Lake City is the nearest mirror to Boise, but the CDN was faster from every vantage point. From Onyx it was 46.7 / 19.9 = 2.3 times faster; from the Codespace 3.6 times.

`example.com` did not resolve to one fixed address. Across all measurements,
two addresses appeared: 104.20.23.154 (in 104.20.16.0/20) and 172.66.147.243
(in 172.66.144.0/20). The laptop observed 104.20.23.154, while Onyx and
Codespace observed both. RIPEstat says AS13335, Cloudflare, announces both.

According to section 5.4, there are two reasons that one address can be close to all three vantage points at once:

- IP-Anycast (Section 5.4.4): AS13335 advertises the same CIDR prefix from multiple geographically dispersed edge locations over eBGP (Section 5.4.2), rather than from a single server.

- BGP Route Selection & Hot Potato Routing (Section 5.4.3): Each vantage point's network picks a route using BGP rules (local preference, shortest AS-PATH, and hot potato routing to the lowest-cost NEXT-HOP gateway via intra-AS costs) and sets (x, I) in its forwarding table, routing each vantage point to a nearby edge pop—though actual RTT still depends on peering/transit paths and intra-AS costs rather than raw physical distance alone.

### Chapters 6 and 7 - The link layer and wireless

#### 7. Which addresses change

| Vantage point | Gateway IP    | Gateway MAC       | OUI      | Vendor               |
| :------------ | :------------ | :---------------- | :------- | :------------------- |
| Laptop        | 192.168.12.1  | f8:3e:b0:43:ab:02 | F8:3E:B0 | Arcadyan Corporation |
| Onyx          | 132.178.227.1 | 0c:d0:f8:cf:ec:eb | 0C:D0:F8 | Cisco Systems        |
| Codespace     | 10.0.0.1      | 12:34:56:78:9a:bc | 12:34:56 | None                 |

**One segment of the Japan download (trial 1), sent by my laptop**

| Where                              | Source MAC                                                       | Destination MAC                                                 | Source IP:port                  | Destination IP:port |
| :--------------------------------- | :--------------------------------------------------------------- | :-------------------------------------------------------------- | :------------------------------ | :------------------ |
| Leaving my laptop                  | 66:f7:47:39:2a:78 (me)                                           | f8:3e:b0:43:ab:02 (gateway)                                     | 192.168.12.235:50409            | 150.65.7.130:443    |
| Leaving the gateway (first router) | Gateway's WAN-side link address which is not visible from laptop | Next-hop router's link address which is not visible from laptop | 172.56.148.69:NAT-assigned-port | 150.65.7.130:443    |

- **Changed:** both MAC addresses. A MAC address is good for one link only. Each router takes the frame apart and builds a new one for the next link, with ARP giving it the next MAC (section 6.4.1 and section 6.4.2).
- **Changed (because of NAT):** the source IP address and source port. The gateway rewrites them to its public address ( this is a NAT behavior that was mentioned in section 4.3.4).
- **Did not change:** the destination IP and port, 150.65.7.130:443. They stay the same all the way to Japan.

The Codespace MAC has no vendor. `0x12 = 00010010` in binary, and its
second-lowest bit is 1, which means that address is locally administered.

#### 8. Who checked your bytes

| Check                                                  | Layer       | What it covers                                                    | Where it is checked                                          | Catches Trudy?                                            |
| :----------------------------------------------------- | :---------- | :---------------------------------------------------------------- | :----------------------------------------------------------- | :-------------------------------------------------------- |
| 802.11 FCS (CRC-32) (section 6.2.3 and section 7.3)    | Link        | The whole 802.11 frame                                            | Every Wi-Fi hop (my laptop and the access point)             | No                                                        |
| WPA2/WPA3 CCMP MIC (8 B)                               | Link        | The frame body, keyed with the Wi-Fi key                          | The Wi-Fi hop only                                           | Only on the air, and only against someone without the key |
| Ethernet CRC-32 (section 6.2.3 and section 6.4.2)      | Link        | The whole Ethernet frame                                          | Every wired hop                                              | No                                                        |
| IPv4 header checksum (section 4.3.1 and section 6.2.2) | Network     | The 20-byte IP header only, not the data                          | Every router (each one recomputes it, since the TTL changes) | No                                                        |
| TCP checksum (section 6.2.2)                           | Transport   | TCP header, data, and a pseudo-header with the IP addresses       | The two ends only (my NAT gateway also recomputes it)        | No                                                        |
| TLS AES-GCM tag (section 8.3)                          | TLS         | Each record's content, with the record header and sequence number | The two ends only: the server and curl                       | **Yes**                                                   |
| gzip CRC-32 (section 6.2.3)                            | Application | The uncompressed file                                             | Only when someone runs `gunzip`                              | No                                                        |

- CRCs (Section 6.2.3) and checksums (Section 6.2.2, along with Sections 3.3.2 and 4.3.1) catch accidental bit flips from random or burst channel noise—such as wireless interference or a bad cable—rather than deliberate tampering, which can still evade detection via recomputed checks or undetected bit errors. Anyone can compute them, because they have no key. Trudy changes a byte, then recomputes the CRC or checksum, and the receiver accepts it.
- The Wi-Fi MIC is keyed, but only the Wi-Fi network has the key. It ends at the access point, so it protects nothing on the rest of the path.
- **TLS is the only end-to-end check that would catch Trudy anywhere along the path** Its tag is a MAC computed with a key that only the server and curl have. The keys are derived from ephemeral Diffie-Hellman during the handshake, so Trudy never sees them. Without the key, she cannot make a valid tag for a changed record, and curl drops the connection. The Wi-Fi CCMP MIC could catch a link-local attacker without the Wi-Fi key, but it protects only the laptop-to-access-point hop.

#### 9. Your laptop's link

From the header of `measurements-laptop.txt`:

| Item              | Value                           |
| :---------------- | :------------------------------ |
| Link              | Wi-Fi 802.11ax (Wi-Fi 6), 5 GHz |
| Channel and width | 149, 80 MHz                     |
| Signal            | −62 dBm                         |
| Noise             | −89 dBm                         |
| Transmit rate     | 648 Mbit/s (MCS 6)              |
| Security          | WPA2/WPA3 Personal              |

The header values are the ones `system_profiler` reported when the script started. The Utah download ran about a minute later (00:46:52 UTC). 802.11 changes its rate as the signal changes, so 648 Mbit/s is the rate at that moment, not a constant. The header only prints the MCS index (6) and the rate (648), and I did not reconcile the two against the 802.11ax rate tables, so I use 648 Mbit/s only as the reported transmit rate.

SNR = signal − noise = −62 dBm − (−89 dBm) = **27 dB**. Both are in dBm, so subtracting them gives the ratio in dB.

**Rate vs. the Utah download**

| Trial  | curl speed (size / total time)    | % of 648 | Transfer only (size / (total − starttransfer)) | % of 648 |
| :----- | :-------------------------------- | -------: | :--------------------------------------------- | -------: |
| Utah 1 | 14,041,152 B/s × 8 = 112.3 Mbit/s |    17.3% | 13,335,627 × 8 / 0.762 s = 140.0 Mbit/s        |    21.6% |
| Utah 2 | 14,412,079 B/s × 8 = 115.3 Mbit/s |    17.8% | 13,335,627 × 8 / 0.743 s = 143.5 Mbit/s        |    22.1% |

I predicted about 50% of the link rate. I got 17 to 22%, so my prediction was wrong. The 648 Mbit/s Wi-Fi rate was probably not what held it back. Onyx is on a wired campus link and got 127 to 131 Mbit/s from the same mirror, about the same as the laptop. But the Codespace got 252 to 259 Mbit/s from the same mirror, so the mirror and the path can carry about twice what the laptop got.

The likely limit is TCP, not a link. The transfer is also short: 0.74 to 0.76 s, about 14 RTT at 54.6 ms. TCP is still in slow start for part of it and never reaches a steady rate (section 3.7), which lowers the measured speed further. The Codespace has the shortest RTT 30.7 ms, so its window grows fastest.

**What 802.11 spends air time on that switched Ethernet does not** (sections 7.3.1 and 7.3.2)

- Stations in a BSS talk through the access point over one shared radio channel. My TCP ACKs going up and the data coming down share it through CSMA/CA. Wi-Fi 6 (the laptop) divides the channel into OFDMA Resource Units, but the channel is still shared and the AP still relays everything. Full-duplex switched Ethernet has neither contention nor an AP relay.
- A station that senses the channel idle waits a DIFS . Otherwise it picks a random backoff counter and counts it down in idle slots, freezing it while the channel is busy. Optional RTS/CTS reserves air time and eases the hidden terminal problem , but it adds frames and SIFS gaps.
- A sender cannot detect a collision while transmitting, so a collided frame is sent in full. A frame that passes its CRC is answered after a SIFS by a link-layer ACK. With no ACK, the sender backs off for longer and retransmits, and Sequence Control marks it as a retransmission. Each frame also starts with a slow PHY preamble.
- The 802.11 frame in question 1 is 1,528 B against 1,526 B for Ethernet, so the cost is not extra bytes. It is the MAC fields plus control and management frames that use the channel.
- The 648 Mbit/s applies only while a frame's bits are on the air. DIFS and backoff, SIFS and ACKs, RTS/CTS, collisions, retransmissions and MAC framing take the rest, so TCP throughput stays below the transmit rate.

#### 10. Is your link the bottleneck?

Throughput(Mbit/s) = `speed_download` × 8 . The RTT is the minimum connect time from `tlscheck`.Transmit rate for the laptop vantage point is 648 Mbit/s

| Vantage point | Link         |       Utah 1 |       Utah 2 |     Japan 1 |     Japan 2 | RTT Utah | RTT Japan |
| :------------ | :----------- | -----------: | -----------: | ----------: | ----------: | -------: | --------: |
| Laptop        | Wi-Fi        | 112.3 Mbit/s | 115.3 Mbit/s | 12.4 Mbit/s |  5.7 Mbit/s |  54.6 ms |  179.2 ms |
| Onyx          | Wired campus | 131.2 Mbit/s | 126.6 Mbit/s |  9.0 Mbit/s |  4.0 Mbit/s |  41.5 ms |  132.2 ms |
| Codespace     | Azure        | 258.6 Mbit/s | 251.7 Mbit/s | 17.6 Mbit/s | 27.0 Mbit/s |  30.7 ms |  106.5 ms |

- For Utah, the laptop's Wi-Fi link was not the bottleneck. The laptop's best Utah rate was 115.3 Mbit/s, only 18% of its 648 Mbit/s Wi-Fi rate (115.3 / 648). The Codespace got about 2.2 times as much (251.7 Mbit/s) from the same server, so the server and the path can go faster. Onyx has 41.5 ms RTT, got about the same as the laptop so the limit is not on the Wifi hop. I suspected that this is TCP slow start over a short transfer.
- For Japan, the laptop's Wi-Fi link was not the bottleneck either. The laptop's best Japan rate was 12.4 Mbit/s, only 2% of 648 Mbit/s (12.4 / 648). All three vantage points were slow to Japan (4.0 to 27.0 Mbit/s), so the cause is the long path.

**What limits Japan: TCP's window and the RTT** (section 3.7)

- TCP sends at most one congestion window (cwnd) per RTT, so throughput ≈ cwnd / RTT. cwnd grows only when ACKs come back, so a long RTT also makes it grow slowly.
- Slow start begins at 10 MSS (14,480 B, RFC 6928) and doubles each RTT. To send 13,335,627 B in slow start only: 14,480 × (2^k − 1) ≥ 13,335,627, so **k = 10 RTT**.
- Utah from the laptop: 0.762 s / 54.6 ms = **14 RTT**, close to slow start.
- Japan from the laptop: 7.83 s / 179.2 ms = **44 RTT** (trial 1) and 94 RTT (trial 2). TCP probably left slow start early on a loss and then grew by only 1 MSS per RTT in congestion avoidance. My data does not show the loss directly.
- Average data in flight = throughput × RTT: Japan 1,545,198 B/s × 0.1792 s = 277 KB; Utah 14,412,079 B/s × 0.0546 s = 787 KB.
- RTT is not the only factor. The Codespace had the shortest RTT to Japan and the best throughput, but Onyx (132.2 ms) did worse than the laptop (179.2 ms). Loss on each path also matters.

**If the Wi-Fi rate dropped during the Japan download** (sections 3.7, 7.3)

- If the new rate stays above what TCP is sending (about 12 Mbit/s), TCP barely notices.
- If it drops below that, frames queue at the access point and the RTT grows. If the queue overflows, packets are lost.
- 802.11 retransmissions can hide some losses, but each one adds delay.
- TCP sees a loss as 3 duplicate ACKs and halves cwnd, or as a timeout and sets cwnd to 1 MSS. With a 179 ms RTT, cwnd takes many RTTs to grow back, so one rate drop can cost seconds.

### Chapter 8 - Security

#### 11. The handshake

Ratio = minimum handshake / minimum connect. The connect time is 1 RTT, so the ratio is the handshake in RTTs.

| Target      | Laptop ratio | Laptop group          | Onyx ratio | Onyx group            | Codespace ratio | Codespace group       |
| :---------- | -----------: | :-------------------- | ---------: | :-------------------- | --------------: | :-------------------- |
| Boise State |         1.32 | X25519MLKEM768        |       1.26 | x25519                |            1.83 | X25519                |
| CDN         |         1.17 | X25519MLKEM768        |       1.76 | x25519                |            1.96 | X25519                |
| Utah        |         1.19 | X25519MLKEM768        |       1.13 | x25519                |            1.14 | X25519                |
| California  |         1.21 | x25519                |       1.54 | x25519                |            1.28 | X25519                |
| New York    |         1.07 | X25519MLKEM768        |       1.07 | x25519                |            1.03 | X25519                |
| Germany     |         1.13 | x25519                |       1.06 | x25519                |            1.04 | X25519                |
| **Japan**   |     **2.08** | **secp256r1 (P-256)** |   **2.07** | **secp256r1 (P-256)** |        **2.05** | **secp256r1 (P-256)** |

Every target except Japan has about 1 RTT. The extra time is 2 to 21 ms, which is crypto and server work, not a round trip. Some ratios look high (the CDN from the Codespace is 1.96), but the ratio is not a pure RTT count: it includes one RTT plus cryptographic and server-processing time. Because the Codespace RTT is only 5.0 ms, the 4.8 ms of extra processing makes the ratio look nearly two; it is still far less than another full RTT.

Japan has about 2 RTT at every vantage point. The extra time is one more full RTT each time (192.9 ≈ 179.2, 141.2 ≈ 132.2, 111.8 ≈ 106.5).

I ran this command in my terminal :

`"$(brew --prefix openssl@3)/bin/openssl" s_client -connect ftp.jaist.ac.jp:443 -servername ftp.jaist.ac.jp -tls1_3 -trace </dev/null`

The output showed:

```
ServerHello, Length=84
Random:
  gmt_unix_time=0xCF21AD74
  random_bytes: E59A6111BE1D8C021E65B891C2A211167ABB8C5E079E09E2C8A8339C
```

The `CF21AD74...` random value is the TLS 1.3 `HelloRetryRequest` marker.

The trace also showed a second `ClientHello`, confirming the retry.

In TLS 1.3 (Section 8.6.2, RFC 8446), a normal handshake takes 1 RTT to negotiate cryptographic parameters and establish a shared ephemeral Master Secret. Here, the client offered `X25519MLKEM768` and `X25519` key shares in its first
`ClientHello`, but JAIST selected `secp256r1` (P-256), for which the
client had not sent a key share. The server therefore replied with a
`HelloRetryRequest` asking for a P-256 share. The client sent a second
`ClientHello` containing that share, so the retry added one RTT. This is
consistent across all three vantage points: Japan is the only target at
about two RTTs, and all three measurements report `secp256r1` as the
selected group.

#### 12. The cipher suite

Connection: laptop → Utah, `TLSv1.3 TLS_AES_256_GCM_SHA384 X25519MLKEM768`.

| Part             | What it is                                                         | What it provides                                                                       |
| :--------------- | :----------------------------------------------------------------- | :------------------------------------------------------------------------------------- |
| `TLS_AES_256`    | AES block cipher with a 256-bit key                                | **Confidentiality**: encrypts each record (section 8.2)                                |
| `GCM`            | Galois/Counter Mode: counter-mode encryption plus a 16-byte tag    | **Integrity**: the tag on each record (an AEAD, section 8.3)                           |
| `SHA384`         | Hash for HKDF key derivation and the handshake transcript          | Makes the keys, and the Finished messages prove the handshake was not changed          |
| `X25519MLKEM768` | Key exchange: X25519 elliptic-curve Diffie-Hellman plus ML-KEM-768 | A shared secret that only the two ends know, new for each connection (forward secrecy) |

Authentication is not in the name. In TLS 1.3 the suite names only the record cipher and the hash. The server sends its certificate chain, then a CertificateVerify message. That message is a signature over the whole handshake so far, made with the private key of the certificate.
XMission's certificate has a RSA key , so the signature is RSA-PSS. My client checks it with the public key in the certificate, and checks the certificate with the chain up to a root it trusts (section 8.3).
Only the real XMission has the private key, so only it can make that signature. That ties the Diffie-Hellman keys to the name `*.xmission.com`.

- In section 8.2 and 8.6, we know that ML-KEM-768 is a post-quantum key encapsulation mechanism (NIST FIPS 203), which protects against **"harvest now, decrypt later"**. Someone can record my encrypted traffic today. If they get a large quantum computer later, Shor's algorithm breaks X25519 and gives them the key. The secret comes from both X25519 and ML-KEM. An attacker must break both, so the connection is at least as strong as plain X25519 today, and stays safe later if ML-KEM holds.

#### 13. Who vouches for whom

**`www.boisestate.edu`: the same chain at all three vantage points**

```
 chain 0  CN=boise-state.implem-fe4.ps-pantheon.com     (leaf, 89 days)
             | signed by
 chain 1  Let's Encrypt YR1                             (intermediate)
             | signed by
 chain 2  ISRG Root YR                                  (cross-signed copy)
             | signed by
 [store]  ISRG Root X1                                  (not sent; in each machine's trust store)
```

The `root` line is the same in all three files: "chain 2 is signed by ISRG Root X1".

**A mirror: `mirrors.xmission.com` (Utah)**

```
 chain 0  CN=*.xmission.com                             (leaf, 198 days)
             | signed by
 chain 1  DigiCert Global G2 TLS RSA SHA256 2020 CA1    (intermediate)
             | signed by
 [store]  DigiCert Global Root G2                       (not sent)
```

| Vantage point | Where the Utah chain ends for `tlscheck`                            |
| :------------ | :------------------------------------------------------------------ |
| Laptop        | chain 1 is signed by DigiCert Global Root G2                        |
| Onyx          | **chain 0** is signed by DigiCert Global G2 TLS RSA SHA256 2020 CA1 |
| Codespace     | chain 1 is signed by DigiCert Global Root G2                        |

**Where each chain ends, and where the last certificate came from**

- The server sent the leaf and its intermediates, but not the trust anchor. Each machine built the chain until it reached a certificate already trusted in the local OpenSSL trust store. Laptop and Codespace anchored the Utah chain at DigiCert Global Root G2; Onyx anchored it at the DigiCert intermediate already in its trust store.
- Laptop: the store of Homebrew's OpenSSL 3.5 (`cert.pem` in its OPENSSLDIR), built from the Mozilla CA list and the macOS system roots.
- Onyx: the RHEL system store, `/etc/pki/tls/certs/ca-bundle.crt`, from the `ca-certificates` package (`update-ca-trust`).Onyx's store also holds DigiCert's intermediate CA.
- Codespace: the Ubuntu system store, `/etc/ssl/certs/`, from the `ca-certificates` package.

I said all three would get the same `www.boisestate.edu` chain in my prediction. That was right: same leaf, same intermediates, same root. Fastly's anycast may send each vantage point to a different server, but they all use the same certificate.

**Validity of each leaf** (the `valid` line, the same at all three vantage points)

| Target      | Leaf CA                         | Valid in total |
| :---------- | :------------------------------ | -------------: |
| Boise State | Let's Encrypt YR1               |        89 days |
| CDN         | Cloudflare TLS Issuing ECC CA 3 |        90 days |
| Utah        | DigiCert                        |       198 days |
| California  | Let's Encrypt YE1               |        89 days |
| New York    | SSL.com                         |       198 days |
| Germany     | GEANT / HARICA                  |       198 days |
| Japan       | Let's Encrypt YE2               |        89 days |

There are several reasons that the CA issue them short was because of the following:

- If a private key is stolen, or a certificate is issued by mistake, revocation does not reliably stop it. A short lifetime is the backstop: the certificate stops working soon anyway.
- The name-to-key binding is checked again at each renewal, so a domain that changes owner cannot be used for long.
- It forces automation. Automated renewal makes it easy to move to new keys and algorithms quickly.

#### 14. Five ways to fail

| Host                        | Exit      | Check failed | Property it protects (section 8.1)                                     | OpenSSL's verdict                            | Agree? |
| :-------------------------- | :-------- | :----------- | :--------------------------------------------------------------------- | :------------------------------------------- | :----- |
| `expired.badssl.com`        | 2 / 2 / 2 | dates        | End-point authentication (an old binding may have a leaked key)        | certificate has expired                      | Yes    |
| `wrong.host.badssl.com`     | 2 / 2 / 2 | name         | End-point authentication (it is a valid certificate, for another name) | hostname mismatch                            | Yes    |
| `self-signed.badssl.com`    | 2 / 2 / 2 | root         | End-point authentication (nobody I trust vouches for it)               | self-signed certificate                      | Yes    |
| `untrusted-root.badssl.com` | 2 / 2 / 2 | root         | End-point authentication                                               | self-signed certificate in certificate chain | Yes    |
| `revoked.badssl.com`        | 0 / 0 / 0 | none         | –                                                                      | ok                                           | Yes    |

The links check (message integrity of the certificates) passed for all five. If authentication fails, confidentiality fails too. I could be encrypting to Trudy, and she could read everything. OpenSSL agreed with my four checks every time.

`revoked.badssl.com` was the only one that passed because its certificate is in date, matches the name, and chains to ISRG Root X2. The CA revoked it, but nothing in the certificate shows that. Therefore, in order to catch it, `tlscheck` would have to ask the CA. It would read the CRL Distribution Points extension in the leaf, download the CA's certificate revocation list, check the list's signature, and look for the leaf's serial number. The other way is OCSP: ask the CA's responder, or read a stapled OCSP response from the handshake. Let's Encrypt (the CA here) now publishes only CRLs.

A browser checks that every certificate that signs another one is marked as a CA (`basicConstraints: CA:TRUE`, plus key usage `keyCertSign`) this is from a specification rule (RFC 5280). If nobody checked it, one could get a normal leaf certificate for their own domain, which is easy and legal, and use its key to sign a certificate for `www.boisestate.edu`. Every signature would check, the chain would end at a trusted root, and the dates and the name would pass. My four checks would accept it, and one could pretend to be any site. Browsers also check other things: Certificate Transparency SCTs, extended key usage `serverAuth`, and name constraints.

There are a few reasons that a perfect chain is worth nothing without the root:

- The links check proves only that each certificate was signed by the next one. It does not say who the next one is.
- Anyone can make a key pair and a self-signed "BadSSL Untrusted Root CA", then sign any certificate they want with it. Trudy can do the same for `www.boisestate.edu`, and her chain will also check perfectly.
- Trust has to start from a key I got some other way. The trust store comes with my operating system, not from the network. According to section 8.3, the root check is the only one that ties the chain to that store.

#### 15. What the network still sees

Vantage point: laptop, behind the T-Mobile Home Internet gateway (NAT)

| What                                                                        | My numbers                                                                                         | Encrypted by TLS 1.3? |
| :-------------------------------------------------------------------------- | :------------------------------------------------------------------------------------------------- | :-------------------- |
| Addresses and ports, inside the NAT                                         | 192.168.12.235:50409 → 150.65.7.130:443, and :50410 for trial 2                                    | No                    |
| Addresses and ports, after the NAT                                          | 172.56.148.69:(port the NAT chose) → 150.65.7.130:443                                              | No                    |
| Who owns the server                                                         | 150.65.7.130 is in 150.65.0.0/16, AS17932 JAIST (public RIPEstat data)                             | No                    |
| The site name                                                               | DNS query for `ftp.jaist.ac.jp`, and the SNI `ftp.jaist.ac.jp` in the ClientHello                  | No                    |
| When                                                                        | 2026-12-09 00:46:54 UTC and 00:47:03 UTC                                                           | No                    |
| How long                                                                    | 8.63 s and 18.72 s                                                                                 | No                    |
| How much                                                                    | About 13.3 MB down each time (13,335,627 B of file + about 18 KB of TLS record overhead + headers) | No (the sizes)        |
| Earlier visits                                                              | 5 `tlscheck` handshakes to the same server 30 s before (00:46:24 UTC)                              | No                    |
| RTT and the HelloRetryRequest                                               | About 179 ms RTT. The ServerHello asked for P-256.                                                 | No                    |
| Fingerprint, packet sizes and timing                                        | ClientHello cipher list, groups and extension order (curl with LibreSSL); TCP flags, windows, TTL  | No                    |
| URL path `/debian/dists/trixie/main/binary-amd64/Packages.gz`, HTTP headers | –                                                                                                  | **Yes**               |
| The server's certificate chain                                              | –                                                                                                  | **Yes**               |
| The file's content                                                          | –                                                                                                  | **Yes**               |

Below shows what TLS1.3 encrypted and what are on the clear:

- **Encrypted:** everything after the ServerHello. That is the server's certificate (new in TLS 1.3; TLS 1.2 sent it in the clear), the HTTP request and response, and the file.
- **Clear: IP and TCP headers.** (section 8.6) TLS runs on top of TCP. Every router must read the IP header to forward the packet, and my NAT must read and change the addresses and ports.
- **Clear: the SNI.** The client sends it before any keys exist. The server needs it to choose which certificate to send, because many sites share one address. Encrypted Client Hello (ECH) can hide it, but the server must support it.
- **Clear: DNS.** curl used ordinary DNS, which TLS does not cover at all.
- **Clear: sizes and timing.** TLS protects connection contents, not that you connected, who you connected to, how much, or when. Unpadded TLS record lengths and TCP packet timing still reveal the 5 tlscheck handshakes at 00:46:24 UTC, the two downloads at 2026-12-09 00:46:54 UTC (8.63 s) and 00:47:03 UTC (18.72 s), the ~179 ms RTT, and the 13,335,627 B file size (matching a public file on the mirror).

---

## Task 6 - Catch the Agent

- **Quote from Agent Session:** While reviewing my answer to Question 15, the agent wrote (`session-3.md`, around line 8558):

  > "The NAT’s external source port was **not measured**, so label it as “NAT-selected, not recorded” rather than implying a known value."

  My report said "172.56.148.69:(port the NAT chose)". The agent called this wording something to "tighten".

- **Verification Method:** I compared the agent's advice with the wording in Task 5, Question 15 and with section 4.3.4 of the textbook. The NAT picks the external source port itself and puts it in its translation table, so a specific port exists for every connection. My measurements on the laptop only saw the inside address and port (`192.168.12.235:50409`), because the NAT rewrites the port after the packet leaves the laptop. The report text "port the NAT chose" says exactly that and does not claim a number.
- **Explanation & Correct Answer:** The agent mixed up "not known to us" with "not a known value". The external port is a known value: the NAT chose it, and the NAT (and whoever runs it) knows it. I just did not capture it. "(port the NAT chose)" is already accurate and does not imply that I measured it, so it needs no change. Labelling it "NAT-selected, not recorded" would be a different claim, and the existing wording is better. When I pointed this out in `session-3.md` (around line 8569), the agent agreed and kept the original wording.
