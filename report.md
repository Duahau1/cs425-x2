# Project Report

**Name:** Van Nguyen

**Class:** CS425

**Project Name:** X2 - Final Alternative: Anatomy of a Secure Connection

**Laptop link used:** Wifi

---

## Task 3 - Predictions

> Write these BEFORE running any measurement, paste them into the agent session, and ask it to comment.

### 1. TLS 1.3 round trips and the Japan handshake

According to chapter 8.6 of the textbook, for TLS 1.3 the standard full handshake takes 1 RTT where we have the following steps:

- Client Hello ($\rightarrow$ 0.5 RTT): Sends supported cipher suites, nonce, and preemptive Diffie-Hellman (DH) public key shares.
- Server Hello + Finished ($\leftarrow$ 0.5 RTT): Server derives the Master Secret using the client's public DH share, then replies with its own public DH share, Certificate, and Finished message. (1 RTT complete)

The connect time also takes roughly 1RTT due to TCP 3 way handshake according to chapter 3.5 from the textbook

Therefore, my assumption is they should be the same in the ideal case.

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

_The raw output is in `measurements-laptop.txt`, `measurements-onyx.txt` and `measurements-codespace.txt` (unedited)._

| Vantage point | Commit (`git rev-parse --short HEAD`) | Run date (UTC) | Run time (s) | Failed targets |
| :------------ | :------------------------------------ | :------------- | :----------- | :------------- |
| Laptop        | 67bd42b                               | 2026-12-09T00:18:24Z | 56      | 0              |
| Onyx          | 1c91764                               | 2026-12-09T00:24:45Z | 146     | 0              |
| Codespace     | 1fecf86                               | 2026-12-09T00:31:04Z | 53      | 0              |

Notes (anything odd during the runs, retries of badssl.com hosts, missing `mtr`, etc.):

- Laptop: Wi-Fi (802.11ax, 5 GHz channel 149, 80 MHz, transmit rate 612). `mtr` is installed on the Mac (Homebrew) but needs root, and the script may not use `sudo`, so both route sections print mtr's "Failure to open IPv4 sockets" error and the script's "may need sudo; continuing" note.
- Laptop: this is the third run of `measure.sh laptop`. Each run replaced the file from the one before it. The first had `untrusted-root.badssl.com` drop the connection twice in a row (exit status 1 on the retry too), and the second ran before `mtr` was installed. The table and the submitted file are from this third run.
- Laptop: `expired`, `wrong-host` and `self-signed` each exited 1 on the first attempt (connection dropped) and 2 on the retry, as the script is designed to do.
- Onyx: `mtr` worked without `sudo`. One `badssl.com` host exited 1 on its first attempt and 2 on the retry (the others exited 2 directly).
- Codespace: `mtr` is not installed, so the route sections print a note.
- Onyx and Codespace headers show a stray `brew: command not found` line from the script's header (the Mac-only Homebrew OpenSSL check). It is harmless. The code in `tlscheck.c`, `Makefile` and `measure.sh` is identical for all three commits.

## Task 5 - Analysis

### Looking back - Chapters 1 through 4

#### 1. Encapsulation

#### 2. Counting round trips

### Chapter 5 - The network layer, control plane

#### 3. Who owns your addresses

#### 4. The AS path

#### 5. Link state and distance vector by hand

#### 6. Near is not fast

### Chapters 6 and 7 - The link layer and wireless

#### 7. Which addresses change

#### 8. Who checked your bytes

#### 9. Your laptop's link

#### 10. Is your link the bottleneck?

### Chapter 8 - Security

#### 11. The handshake

#### 12. The cipher suite

#### 13. Who vouches for whom

#### 14. Five ways to fail

#### 15. What the network still sees

---

## Task 6 - Catch the agent

- **What the agent said (quote from `session-N.md`):**
- **How I checked it:**
- **The correct answer:**
