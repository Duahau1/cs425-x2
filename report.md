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

| Vantage point | Commit (`git rev-parse --short HEAD`) | Run date (UTC)       | Run time (s) | Failed targets |
| :------------ | :------------------------------------ | :------------------- | :----------- | :------------- |
| Laptop        | e4c8b93                               | 2026-12-09T00:45:53Z | 89           | 0              |
| Onyx          | e4c8b93                               | 2026-12-09T00:47:51Z | 125          | 0              |
| Codespace     | 4a86d91                               | 2026-12-09T00:51:38Z | 39           | 0              |

Notes (anything odd during the runs, retries of badssl.com hosts, missing `mtr`, etc.):

- Laptop: Wi-Fi (802.11ax, 5 GHz channel 149, 80 MHz). `mtr` is installed on the Mac (Homebrew) but needs root, and the script may not use `sudo`, so both route sections print mtr's "Failure to open IPv4 sockets" error and the script's "may need sudo; continuing" note.
- Laptop and Onyx: the files were run more than once, each run replacing the last. An earlier run had a stray `brew: command not found` line in the Linux headers (my script called `brew` without checking it exists). I fixed `measure.sh` (commit `e4c8b93`) and reran every vantage point so all three headers come from the fixed script. The laptop and Onyx show `e4c8b93`; the Codespace shows `4a86d91`, a later commit that only added result and report files, so the code is identical. The table and submitted files are from these reruns.
- Retries: on the laptop `expired` and `wrong-host` exited 1 (connection dropped) on the first attempt and 2 on the retry. On Onyx only `wrong-host` did. The other hosts exited 2 directly. `revoked` exited 0 everywhere.
- Onyx: `mtr` worked without `sudo`.
- Codespace: `mtr` is not installed, so the route sections print a note. None of the badssl.com hosts needed a retry.

## Task 5 - Analysis

### Looking back - Chapters 1 through 4

#### 1. Encapsulation

Download: `Packages.gz` from `mirrors.xmission.com`, 13,335,627 bytes, TLS 1.3 `TLS_AES_256_GCM_SHA384`. Laptop link: Wi-Fi. Assumptions: MSS 1,460 bytes, 12 bytes of TCP options, no preamble or inter-frame gap counted.\_

- The MSS is 1,460 bytes and the TCP options use 12 bytes, so each full segment carries 1,460 − 12 = **1,448 bytes** of TLS data.
- The IP packet is 20 + 32 + 1,448 = 1,500 bytes, which is exactly the MTU.

  **Drawing 1 - the link my laptop used (Wi-Fi, 802.11 frame)**

Base on figure 7.26 (802.11 frame format) in section 7.3 of the text book , below is the stack of headers with B as bytes:

```
+---------------------------------------------------------------------+
| 802.11 MAC header  26 B (Frame Control 2B, Duration 2B, Addr1-3 18B, Seq Control 2B, QoS 2B)     |
| CCMP header         8 B (WPA2/WPA3 encryption)                      |
| LLC/SNAP header     8 B (says "this is IPv4")                       |
| +-----------------------------------------------------------------+ |
| | IPv4 header 20 B                                                | |
| | +-------------------------------------------------------------+ | |
| | | TCP header 20 B + options 12 B = 32 B                       | | |
| | | +---------------------------------------------------------+ | | |
| | | | TLS record data 1,448 B                                 | | | |
| | | |  (header 5 B + type 1 B + GCM tag 16 B per 16 KB record)| | | |
| | | |  file bytes = 1,446.06 B                                | | | |
| | | +---------------------------------------------------------+ | | |
| | +-------------------------------------------------------------+ | |
| +-----------------------------------------------------------------+ |
| CCMP MIC            8 B                                             |
| FCS (CRC-32)        4 B                                             |
+---------------------------------------------------------------------+
```

Fraction of the bytes on the link that is the file: file bytes / total frame = _ / _ = \_%

**Drawing 2 - the other link (Ethernet frame)**

Base on section 6.4, below is the header stack:

```
+---------------------------------------------------------------------+
| Preamble + SFD  8 B                                                 |
| Dest MAC 6 B | Src MAC 6 B | Type 2 B (0x0800 = IPv4)               |
| +-----------------------------------------------------------------+ |
| | IPv4 20 B | TCP 32 B | TLS record data 1,448 B (file 1,446.06) | |
| +-----------------------------------------------------------------+ |
| CRC 4 B                                                             |
+---------------------------------------------------------------------+
```

Fraction of the bytes on the link that is the file: file bytes / total frame = _ / _ = \_%

**Comparison and explanation**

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

According to chapter 2.2 in the textbook, for a non-persistent HTTP connection, the estimation for retrieving a single base HTML file is: `Total Response Time = $2 \times RTT$ + File Transmission Time`: 1 RTT for TCP setup and 1 RTT for the HTTP
request/first response byte. HTTPS adds the TLS handshake, so the Utah
downloads take about 3.33--3.44 RTTs to reach the first byte. Japan trial
1 takes 4.46 RTTs, while trial 2 takes 10.01 RTTs because its wait
for the first byte is unusually long. The complete totals are much larger
because `Packages.gz` is 13MB and its transfer takes about
13.6--14.0 RTTs from Utah and 43.7--94.5 RTTs from Japan.

| Tool                      | TLS handshake to Japan |  RTT |
| :------------------------ | ---------------------: | ---: |
| `tlscheck` (minimum of 5) |               386.3 ms | 2.15 |
| curl, trial 1             |               409.2 ms | 2.28 |
| curl, trial 2             |               390.6 ms | 2.18 |

For Japan, `curl`'s TLS phase was **409.2 ms** in trial 1 and
**390.6 ms** in trial 2. `tlscheck` measures only `SSL_connect()` after
the TCP connection, and reported a Japan handshake minimum of **372.1 ms**
and median of **386.3 ms**. Thus, curl differs from the `tlscheck` median by
**22.9 ms** and **4.3 ms**, respectively—only about **0.13 RTT** and
**0.02 RTT** using the 179.2-ms RTT. Compared with the `tlscheck` minimum,
the differences are 37.1 ms and 18.5 ms, which is much less than one RTT.

### Chapter 5 - The network layer, control plane

#### 3. Who owns your addresses

In order to tell which vantage points are behind a NAT, we can compare the interface address which is the address machine itself has and the the public address. In section 4.3.4 in the textbook we know that the NAT replaces the host's private source IP address and source port with the router's own public WAN IP address, which means it the interface address and the public address are different, the we know that certain vantage point is behind a NAT.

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

**Prediction versus observation**

My earlier prediction in Task 3 was **4 ASes** for the Onyx-to-Japan path: Boise State, an
intermediate commercial/research network, Japan's research network, and
JAIST. After resolving the `AS???` MTR hops with RIPEstat, the route contains
**6 distinct ASes**: AS46662 (Boise State), AS46435 (IRON), AS11537
(Internet2), the APAN-JP transit AS (RIPEstat reports AS7660 while MTR labels
the hop AS2907), AS2500 (WIDE), and AS17932 (JAIST). Thus the prediction was
short by **2 ASes**. The raw MTR output alone identifies only four AS numbers
because several intermediate hops do not return AS information.

**Inside one AS (the intra-AS protocol picked the path)**

- Utah: AS46662 → AS6461 → AS3356 → AS6315
  hops 1 to 4 (Boise State), 10 to 11 (Level 3) and 12 to 13 (XMission), and hops 5 (Zayo).
- Japan: AS46662 → AS46435 → AS11537 → AS7660/AS2907 → AS2500 → AS17932
  hops 1 to 4 (Boise State), 5 to 6 (IRON), 7 to 9 (Internet2), 11 to 14 (WIDE).
- At each border, BGP picked the next AS. Inside each AS, an IGP such as OSPF or IS-IS likely picked the routers.

#### 5. Link state and distance vector by hand

#### 6. Near is not fast

| Vantage point | CDN connect min | CDN handshake min | Utah connect min | Utah handshake min | example.com addresses seen            |
| :------------ | --------------: | ----------------: | ---------------: | -----------------: | :------------------------------------ |
| Laptop        |         44.7 ms |           52.4 ms |          54.6 ms |            65.2 ms | 104.20.23.154 (5 of 5)                |
| Onyx          |         11.3 ms |           19.9 ms |          41.5 ms |            46.7 ms | 172.66.147.243 (3), 104.20.23.154 (2) |
| Codespace     |          5.0 ms |            9.8 ms |          30.7 ms |            34.9 ms | 172.66.147.243 (3), 104.20.23.154 (2) |

Salt Lake City is the nearest mirror to Boise, but the CDN was faster from every vantage point. From Onyx it was 46.7 / 19.9 = 2.3 times faster; from the Codespace 3.6 times.

`example.com` did not resolve to one fixed address. Across all measurements,
two addresses appeared: 104.20.23.154 (in 104.20.16.0/20) and 172.66.147.243
(in 172.66.144.0/20). The laptop observed only 104.20.23.154, while Onyx and
Codespace observed both. RIPEstat says AS13335, Cloudflare, announces both.

Using IP-anycast (Section 5.4.4), the CDN assigns the exact same IP address to multiple servers placed in different geographic locations around the world, and each server advertises that IP prefix via BGP. When routers near your Laptop, Onyx, and Codespace receive these multiple BGP advertisements for the same IP, BGP policy and path selection direct each vantage point toward an appropriate nearby CDN edge.

### Chapters 6 and 7 - The link layer and wireless

#### 7. Which addresses change

| Vantage point | Gateway IP    | Gateway MAC       | OUI      | Vendor               |
| :------------ | :------------ | :---------------- | :------- | :------------------- |
| Laptop        | 192.168.12.1  | f8:3e:b0:43:ab:02 | F8:3E:B0 | Arcadyan Corporation |
| Onyx          | 132.178.227.1 | 0c:d0:f8:cf:ec:eb | 0C:D0:F8 | Cisco Systems        |
| Codespace     | 10.0.0.1      | 12:34:56:78:9a:bc | 12:34:56 | None                 |

**One segment of the Japan download (trial 1), sent by my laptop**

| Where                              | Source MAC                       | Destination MAC                  | Source IP:port                    | Destination IP:port |
| :--------------------------------- | :------------------------------- | :------------------------------- | :-------------------------------- | :------------------ |
| Leaving my laptop                  | 66:f7:47:39:2a:78 (me)           | f8:3e:b0:43:ab:02 (gateway)      | 192.168.12.235:50409              | 150.65.7.130:443    |
| Leaving the gateway (first router) | not observable from this capture | not observable from this capture | 172.56.148.69:<NAT-assigned-port> | 150.65.7.130:443    |

- **Changed:** both MAC addresses. A MAC address is good for one link only. Each router takes the frame apart and builds a new one for the next link, with ARP giving it the next MAC (section 6.4.1).
- **Changed (because of NAT):** the source IP address and source port. The gateway rewrites them to its public address (section 4.3.4).
- **Did not change:** the destination IP and port, 150.65.7.130:443. They stay the same all the way to Japan.

The Codespace MAC has no vendor. `0x12 = 00010010` in binary, and its
second-lowest bit is 1, which means that address is locally administered.

#### 8. Who checked your bytes

| Check                    | Layer       | What it covers                                                    | Where it is checked                                          | Catches Trudy?                                            |
| :----------------------- | :---------- | :---------------------------------------------------------------- | :----------------------------------------------------------- | :-------------------------------------------------------- |
| 802.11 FCS (CRC-32)      | Link        | The whole 802.11 frame                                            | Every Wi-Fi hop (my laptop and the access point)             | No                                                        |
| WPA2/WPA3 CCMP MIC (8 B) | Link        | The frame body, keyed with the Wi-Fi key                          | The Wi-Fi hop only                                           | Only on the air, and only against someone without the key |
| Ethernet CRC-32          | Link        | The whole Ethernet frame                                          | Every wired hop                                              | No                                                        |
| IPv4 header checksum     | Network     | The 20-byte IP header only, not the data                          | Every router (each one recomputes it, since the TTL changes) | No                                                        |
| TCP checksum             | Transport   | TCP header, data, and a pseudo-header with the IP addresses       | The two ends only (my NAT gateway also recomputes it)        | No                                                        |
| TLS AES-GCM tag (16 B)   | TLS         | Each record's content, with the record header and sequence number | The two ends only: the server and curl                       | **Yes**                                                   |
| gzip CRC-32              | Application | The uncompressed file                                             | Only when someone runs `gunzip`                              | No                                                        |

- The CRCs and checksums are for random errors: noise on the radio, a bad cable (sections 3.3.2, 4.3.1 and 6.2). Anyone can compute them, because they have no key. Trudy changes a byte, then recomputes the CRC or checksum, and the receiver accepts it. My own NAT gateway proves this: it changes the IP address and port, and then recomputes the TCP checksum.
- The Wi-Fi MIC is keyed, but only the Wi-Fi network has the key. It ends at the access point, so it protects nothing on the rest of the path.
- **TLS is the only end-to-end check that would catch Trudy anywhere along the path** (section 8.3). Its tag is a MAC computed with a key that only the server and curl have. The keys are derived from ephemeral Diffie-Hellman during the handshake, so Trudy never sees them. Without the key, she cannot make a valid tag for a changed record, and curl drops the connection. The Wi-Fi CCMP MIC could catch a link-local attacker without the Wi-Fi key, but it protects only the laptop-to-access-point hop.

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

SNR = signal − noise = −62 dBm − (−89 dBm) = **27 dB**. Both are in dBm, so subtracting them gives the ratio in dB.

**Rate vs. the Utah download**

| Trial  | curl speed (size / total time)    | % of 648 | Transfer only (size / (total − starttransfer)) | % of 648 |
| :----- | :-------------------------------- | -------: | :--------------------------------------------- | -------: |
| Utah 1 | 14,041,152 B/s × 8 = 112.3 Mbit/s |    17.3% | 13,335,627 × 8 / 0.762 s = 140.0 Mbit/s        |    21.6% |
| Utah 2 | 14,412,079 B/s × 8 = 115.3 Mbit/s |    17.8% | 13,335,627 × 8 / 0.743 s = 143.5 Mbit/s        |    22.1% |

- I predicted about 50% of the link rate. I got 17 to 22%. My prediction was wrong.
- The Wi-Fi was not what held it back. Onyx is on a wired campus link and got only 127 to 131 Mbit/s from the same mirror (question 10). So the limit is somewhere past my Wi-Fi.

**What 802.11 spends air time on that switched Ethernet does not** (section 7.3)

- **Sharing one medium.** Wi-Fi is half duplex. My laptop, the access point and every other device on channel 149 take turns. My TCP ACKs going up compete with the data coming down. Full-duplex switched Ethernet sends and receives at the same time, and nobody else is on the cable.
- **CSMA/CA waiting.** Before each send, a station waits a DIFS gap, then a random backoff. Ethernet on a switch has no contention, so it does not wait.
- **Link-layer ACKs.** A Wi-Fi station cannot reliably detect a collision while transmitting, so the receiver waits a SIFS gap and sends an ACK (or a block ACK) for each frame. Ethernet has no link-layer ACK.
- **Preamble.** Each frame starts with a PHY preamble sent at a slow, robust rate.
- **Retransmissions.** A frame lost to noise or a collision is sent again, and the backoff doubles.
- **Extra header bytes.** In question 1, the 802.11 frame has 1,554 bytes, against 1,526 for Ethernet.
- So the 648 Mbit/s is only the rate while one frame's bits are in the air. All the gaps, ACKs and turns come out of that time, so TCP never gets the full transmit rate on Wi-Fi.

#### 10. Is your link the bottleneck?

Throughput = `speed_download` × 8. The RTT is the minimum connect time from `tlscheck`.

| Vantage point | Link             |       Utah 1 |       Utah 2 |     Japan 1 |     Japan 2 | RTT Utah | RTT Japan |
| :------------ | :--------------- | -----------: | -----------: | ----------: | ----------: | -------: | --------: |
| Laptop        | Wi-Fi 648 Mbit/s | 112.3 Mbit/s | 115.3 Mbit/s | 12.4 Mbit/s |  5.7 Mbit/s |  54.6 ms |  179.2 ms |
| Onyx          | Wired campus     | 131.2 Mbit/s | 126.6 Mbit/s |  9.0 Mbit/s |  4.0 Mbit/s |  41.5 ms |  132.2 ms |
| Codespace     | Azure            | 258.6 Mbit/s | 251.7 Mbit/s | 17.6 Mbit/s | 27.0 Mbit/s |  30.7 ms |  106.5 ms |

**Utah:** my link was not the bottleneck. 115 Mbit/s is 18% of 648 Mbit/s, and the Codespace got 2.2 times more from the same server. The limit is past my Wi-Fi: my T-Mobile access link, or the path from it.

**Japan:** my link was even less the bottleneck. 12.4 Mbit/s is 2% of the link rate. Every vantage point was slow to Japan, and the two trials differ by 1.5 to 2.3 times.

**If the Wi-Fi rate dropped during the Japan download (section 7.3):**

- **Rate adaptation and retries:** As signal quality degrades, 802.11 lowers its PHY modulation/coding rate. Corrupted or unacknowledged frames are retransmitted after SIFS/DIFS waits and contention backoff.
- **Queueing:** If the reduced Wi-Fi capacity falls below TCP's sending rate, frames accumulate at the access point, increasing delay and possibly causing buffer loss. If link-layer retries recover the frames, TCP may not see a loss; if delay or loss reaches TCP, it can produce duplicate ACKs or a timeout.
- **TCP recovery:** Duplicate ACKs can trigger fast recovery and reduce `cwnd`; a timeout can reduce `cwnd` to approximately 1 MSS. With a 179 ms RTT, rebuilding the congestion window takes many round trips.

The Japan results are consistent with RTT-limited TCP growth and possible congestion or loss, but the measurements do not prove that an early loss ended slow start. Starting at 10 MSS and doubling the congestion window each RTT would require about 10 RTTs to cover a 13.34 MB file in ideal slow start; loss, congestion avoidance, and the long RTT can make the actual transfer take much longer.

**What limits Japan: TCP's window and the RTT** (Section 3.7)

- **Congestion window & self-clocking (3.7.1):** A TCP sender limits unacknowledged data to $\text{cwnd}$, yielding a send rate of roughly $\text{cwnd} / \text{RTT}$. Because TCP is _self-clocking_ (increasing $\text{cwnd}$ only as ACKs arrive), a long RTT slows window growth.
- **Slow start**: Starting at 10 MSS ($14,480\text{ B}$, RFC 6928) and doubling each RTT, sending the 13.34 MB file in slow start takes **10 RTTs** (or **14 RTTs** starting from 1 MSS).
- **Utah vs. Japan:** Utah finished in **14 RTTs** ($0.762\text{ s} / 54.6\text{ ms}$), staying near slow start. Japan took **44 RTTs** (trial 1) and **94 RTTs** (trial 2) because early loss ended slow start—updating $\text{ssthresh} = \text{cwnd} / 2$—and forced linear **congestion avoidance** (+1 MSS per RTT).
- **In-flight window ($\text{throughput} \times \text{RTT}$):** Japan averaged **277 KB** over a $3.3\times$ longer RTT vs. Utah's **787 KB**.
- **Vantage points:** Codespace ($106.5\text{ ms}$ RTT) had the highest throughput, while Onyx ($132.2\text{ ms}$) trailed my laptop ($179.2\text{ ms}$)—showing that packet loss and how early it forces an exit from slow start matter alongside RTT.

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
