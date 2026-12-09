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

**Facts from my measurements**

| Item                   | Value                                                                                                                       | Where                                                                |
| :--------------------- | :-------------------------------------------------------------------------------------------------------------------------- | :------------------------------------------------------------------- |
| Laptop link            | Wi-Fi, 802.11ax, 5 GHz channel 149 (80 MHz), transmit rate 648 Mbit/s (MCS 6), signal/noise -62/-89 dBm, WPA2/WPA3 Personal | `measurements-laptop.txt`, header ("laptop link", `system_profiler`) |
| TLS version and cipher | TLSv1.3, `TLS_AES_256_GCM_SHA384`, key exchange `X25519MLKEM768`                                                            | `measurements-laptop.txt`, `=== handshake utah ===`                  |
| Utah 4-tuple           | `192.168.12.235:50406 -> 198.60.22.13:443` (curl download, trial 1; `en0` MTU is 1500)                                      | `measurements-laptop.txt`, `=== download utah (trial 1) ===`         |
| File size              | 13,335,627 bytes, HTTP 200                                                                                                  | same section                                                         |

**Drawing 1 - the link my laptop used (Wi-Fi, 802.11 frame)**

Base on section 7.3 from the text book , below is the stack of headers:

```
+---------------------------------------------------------------------+
| 802.11 MAC header  26 B (FC 2, Dur 2, Addr1-3 18, Seq 2, QoS 2)     |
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
