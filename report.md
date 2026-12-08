# Project Report

**Name:** Van Nguyen

**Class:** CS425

**Project Name:** X2 - Final Alternative: Anatomy of a Secure Connection

**Laptop link used:** Wifi

---

## Task 3 - Predictions

> Write these BEFORE running any measurement, paste them into the agent session, and ask it to comment.

### 1. TLS 1.3 round trips and the Japan handshake

- **Prediction:** [number of round trips for the TLS 1.3 handshake; how handshake time compares with connect time to Japan]
- **Reasoning:**

### 2. Autonomous systems from Onyx to Japan

- **Prediction:** [number of different ASes]
- **Reasoning:**

### 3. Which badssl.com hosts fail, and which checks

| Host                      | Fails? | Checks predicted to fail (dates / name / links / root) |
| :------------------------ | :----- | :----------------------------------------------------- |
| expired.badssl.com        |        |                                                        |
| wrong.host.badssl.com     |        |                                                        |
| self-signed.badssl.com    |        |                                                        |
| untrusted-root.badssl.com |        |                                                        |
| revoked.badssl.com        |        |                                                        |

- **Reasoning:**

### 4. Laptop link rate vs. the 13 MB Utah download

- **Link rate:** [Wi-Fi transmit rate or cable link speed, Mbit/s]
- **Prediction:** [faster or slower than the link rate, by roughly how much]
- **Reasoning:**

### 5. Same certificate chain from all three vantage points?

- **Prediction:** [yes / no]
- **Reasoning:**

---

## Task 4 - Measure

_The raw output is in `measurements-laptop.txt`, `measurements-onyx.txt` and `measurements-codespace.txt` (unedited)._

| Vantage point | Commit (`git rev-parse --short HEAD`) | Run date (UTC) | Run time (s) | Failed targets |
| :------------ | :------------------------------------ | :------------- | :----------- | :------------- |
| Laptop        |                                       |                |              |                |
| Onyx          |                                       |                |              |                |
| Codespace     |                                       |                |              |                |

Notes (anything odd during the runs, retries of badssl.com hosts, missing `mtr`, etc.):

- ***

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
