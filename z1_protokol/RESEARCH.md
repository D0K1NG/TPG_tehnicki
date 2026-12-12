# Task 1 research — CRC selection and UART framing

**Engineering recommendation.** Design for **10 transmitted bytes per six-byte telemetry sample**, keep the **five-byte overhead ceiling for every class and every payload**, and keep the transport capable of round-tripping payloads outside the normal traffic profile. For a common CRC that must protect a **2,048-bit codeword**, my byte-aligned choice is **CRC-16 with polynomial `0x1021`**. My packed alternative is the **primitive CRC-12F/3, `0x30F`**. Both meet the specified error distances on a correctly bounded codeword. The decisive question is whether the receiver still checks that codeword after a wire bit changes.

**Which format would I defend?** If the endpoints of the protected record are trusted, the packed wire-domain CRC design in §7C gives four bytes of telemetry overhead and bounded recovery. For one or two substituted bits, or a burst spanning up to eight bits, anywhere in the transmitted frame including its marker and length, §7D gives an in-budget construction with an independent length check and a proof for substitutions within one synchronized frame. It costs more CPU and can discard more clean frames during recovery. The supplied harness flips encoded octets, so I would use the stronger interpretation unless the evaluator specifies otherwise. The concrete failures in §8 are the reason for that distinction.

## 1. What the assignment and evaluator actually require

The primary inputs were the assignment, Task 1 on pp. 2–3 and Appendix A, the actual `protocol.h` and the unmodified `harness.c`. The project is a one-way R1 → R2 link at 115200 baud, 8E1. A telemetry acquisition is six channels of one byte each, every 20 ms. Configuration carries 4–12 bytes less than once a minute. A diagnostic block carries 0–192 bytes once a minute. [Assignment PDF](https://chatgpt.com/library?file_id=libfile_6ebdc7b4f480819193c6f3bc3e3bf4b5&account_id=personal) · [protocol.h](https://chatgpt.com/library?file_id=libfile_20306c1cf9348191a6f2438e222f5032&account_id=personal) · [harness.c](https://chatgpt.com/library?file_id=libfile_f9881814950081919f97e14b0abead69&account_id=personal)

| Question | Reading supported by the inputs | Engineering consequence |
|---|---|---|
| Which traffic has a 1 ms deadline? | Requirement 1 attaches it to acquisition of **one sample**. Only telemetry has sampled channels and a 50 Hz acquisition clock. The other classes describe events or snapshots. | Apply 1 ms to normal six-byte telemetry. A diagnostic transmission can still make telemetry late by occupying the UART. |
| What does “na žici” mean? | Neither the first start bit nor the final stop bit is specified as the measurement point. The harness has no acquisition clock. | Document both. Budget for the last stop bit if possible. Measure from acquisition, including software and queueing. |
| Which traffic has the five-byte cap? | Requirement 2 explicitly covers **every class and every content**. | Count every emitted octet other than the original payload, including escape expansion, delimiters, checks, padding and any per-frame prefix. UART start/parity/stop bits go in the time budget. |
| Must classes have the same fields or overhead? | The assignment requests a byte-level description of each class and gives the designer control of the format. | Classes can share the parser and CRC while using implicit length, distinct start symbols or different overheads. Every valid wire representation must identify its class unambiguously. |
| How long must error coverage hold? | Requirement 3 says frames up to 256 B. The largest normal payload is 192 B. The harness defines `MAXPL=256` as scratch capacity and exercises up to 192 B. | State both the maximum implemented frame and the polynomial's design envelope. Do not silently substitute 192 B or the 36-byte test for the stated 256 B. |
| How much storage and what calls are available? | All decoder state ≤512 B, 8 kB total MCU RAM, no dynamic allocation. The API accepts **one byte** per feed and has reset, with callbacks for completed valid/rejected candidates. | No UART error flags, timestamps, idle event or end-of-stream call are provided. A standalone encoding must finish within its own bytes. Keep partial input bounded. |

### What a passing harness would establish

| Harness section | What the source actually does | What remains to prove |
|---|---|---|
| 1–2, round-trips | §1 calls **telemetry** at 6, 12, 36 and 192 B in four content modes. §2 calls **both** config and block at 0, 4, 8, 12 and 192 B. | Strict config 4–12 rejects required §2 cases. Restricting telemetry to exactly six breaks the test traffic. Support, for example, 0–192 per class in the codec and enforce normal production sizes at the application boundary. This preserves one real sample per frame. |
| 1–2, assertions | §1 records a round-trip failure for display but increments `fails` only for excess overhead. If encoding returns zero, unsigned `w − plen` wraps in §1. §2 checks round-trip and cap. The round-trip predicate compares status, length and payload but does not directly compare class. | Verify class identity and successful decode for every allowed combination. A format must satisfy its own contract even if the exit code misses an error. |
| 3, capacity | Reports wire bytes × 50 for one six-byte example. | Queueing latency, jitter, DMA occupancy and last-stop timing are unmeasured. |
| 4–5, faults | One 36-byte generated telemetry payload. §4 flips every bit of its **encoded bytes**. §5 draws 20,000 pairs with replacement, skips equal indices and permits repeated pairs. Each trial resets the decoder. Only the **last** reported status is inspected if any callback occurred. | No exhaustive pair proof, burst sweep, concatenated damaged stream or universal payload test. An earlier wrong OK followed by BAD can escape the test. A dropped or unfinished frame registers no undetected event. |
| 6–7, recovery | Fixed garbage lengths 1, 3, 7, 17, 40, each followed by four identical 36-byte telemetry frames. Threshold ≥16 OK **in aggregate** out of 20. After 100,000 pseudo-random bytes the decoder retains state and must recover ≥2 of 3 frames. | Losing the first clean frame in **every** §6 trial gives 15/20 and fails. Neither threshold establishes a deterministic byte bound. The C library's `rand()` sequence need not match across platforms. |
| 8, output capacity | Requests a 12-byte config in a four-byte buffer and checks for a zero return. | No guard-byte or sanitizer assertion establishes memory safety. A design with known exact encoded size can check capacity before the first write. |

These observations come from inspection. No C protocol was implemented and the official harness was not run. The computations in §8 are independent experiments with a precisely described candidate. [Test source](https://chatgpt.com/library?file_id=libfile_f9881814950081919f97e14b0abead69&account_id=personal)

## 2. Timing sets a tighter limit on telemetry

At 8E1 one octet costs one start, eight data, one parity and one stop bit. At nominal baud with no idle gaps,

$$
t_{\rm char}=\frac{11}{115200}=95.4861~\mu{\rm s},\qquad
C=\frac{115200}{11}=10472.73~{\rm octets/s}.
$$

In 1 ms there is room for 115.2 bit periods, or **10 complete characters**. Eleven characters need 121 bit periods. With six payload bytes, **four** bytes of framing fit the last-stop interpretation. A fifth framing byte meets the explicit byte cap and takes the frame past the deadline.

| Traffic or case | Payload + overhead | Wire time | Consequence |
|---|---:|---:|---|
| Telemetry with compact class/start | 6 + 3 = 9 B | 859.375 µs | 140.625 µs left for acquisition-to-start delay and gaps |
| Telemetry design target | 6 + 4 = 10 B | 954.861 µs | **45.139 µs** left |
| Telemetry using the entire cap | 6 + 5 = 11 B | 1,050.347 µs | Misses complete-frame deadline even on an idle UART |
| Largest normal config | 12 + 5 = 17 B | 1.623 ms | Even the 12-byte payload alone takes 1.146 ms |
| Largest diagnostic block | 192 + 5 = 197 B | 18.811 ms | Even the payload alone takes 18.333 ms |

**If all three had to finish in 1 ms, the requirement would be impossible at the stated baud rate.** If all three merely had to *start* within 1 ms, frame length alone would not prove impossibility, but simultaneous arrivals on a nonpreemptive UART would still require an admission or scheduling contract.

A ten-byte telemetry sample at 50 Hz consumes **500 wire B/s, 4.774%** of capacity, of which 300 B/s is application data. Eleven bytes would consume 550 B/s or 5.252%. At one maximum block and conservatively one maximum normal config per minute, the ten-byte design averages at most about **503.57 B/s, 4.808%**. Low average utilization says little about a sample arriving just after the UART starts a block.

**Scheduling witness.** On an otherwise idle, periodic link, send the 10-byte sample and then the 197-byte block. Together they occupy 19.765625 ms, leaving **234.375 µs** before the next 20 ms release. This is feasible at nominal baud if processing, jitter, baud tolerance and gaps fit the respective margins. Defer a pending config to a different period. Admit a lower-priority frame only if its worst-case finish leaves the next sample's reserved window free. A priority queue alone cannot interrupt bytes already committed to the UART/DMA. Even one whole character left to send takes more than the ten-byte design's 45.139 µs slack. Fragmenting a diagnostic block would require an explicit agreement on reassembly and which unit pays the overhead. Measure acquisition and UART TX on a common timebase for a target-level claim.

## 3. CRC mathematics from the transmitted bits

### What is divided, and what the receiver checks

Each bit is a coefficient in $\mathrm{GF}(2)$. For example, `1101` denotes $M(x)=x^3+x^2+1$. Coefficient addition and subtraction are XOR. Polynomial multiplication shifts and XORs terms. Division by a monic polynomial cancels the leading term by XORing a shifted copy of the divisor. A degree-$r$ generator $g(x)$ has $r+1$ coefficients but the remainder fits in $r$ bits. We require its constant coefficient to be one.

For the zero-initialized systematic construction, the sender divides **$M(x)x^r$ by $g(x)$**. Write $M(x)x^r=Q(x)g(x)+R(x)$ with $\deg R<r$. It transmits $C(x)=M(x)x^r+R(x)=Q(x)g(x)$. The receiver divides the **entire received codeword** by the same $g$. If the channel adds an error polynomial $E$, its remainder is

$$
(C+E)\bmod g = E\bmod g.
$$

Thus an error is undetected **exactly when $g$ divides $E$**. Fixed initialization and final XOR can turn the valid set into a coset at a fixed length. Differences between equal-length valid words still obey the same test. A change of length is a different problem.

**Worked division.** Take `1101` and $g=x^3+x+1$ (`1011`). The augmented dividend is `1101000`. XOR `1011000` to obtain `0110000`, XOR `0101100` to obtain `0011100`, then XOR `0010110` to obtain `0001010` and `0001011` to obtain `0000001`. The three-bit remainder is `001`. The transmitted word is `1101001` and divides with remainder zero. The three conceptual zeros reserve the check positions. They consume no additional wire bits beyond the three transmitted check bits. [Peterson & Brown, 1961](https://doi.org/10.1109/JRPROC.1961.287814)

### From the syndrome to three guarantees

Let $n$ count the **protected codeword bits, including check bits**. Let $k=n-r$ count the dataword bits, including any protected header. A burst of span $b$ has a flipped first and last bit, with arbitrary bits between them. For example, `10000001` has weight two and span eight.

| Error pattern | Derivation | Exact design condition |
|---|---|---|
| Single bit $E=x^i$ | Since $g(0)=1$, $x$ is invertible modulo $g$. No nonconstant $g$ of this form divides a monomial. | Any such CRC detects every single-bit substitution, including in its check field. |
| Two distinct bits $E=x^j(x^d+1)$, $d>0$ | Cancel the invertible $x^j$. The error is invisible iff $x^d\equiv1\bmod g$. Define $t=\operatorname{ord}_g(x)$ as the smallest positive such exponent. Invisible separations are exactly the multiples of $t$. | Every pair in an $n$-bit word is detected iff **$n\le t$**. At $n=t+1$, flip positions 0 and $t$. |
| Burst $E=x^jB(x)$ of span $b$ | $B(0)=1$ and $\deg B=b-1$. If $b\le r$, a nonzero polynomial of this degree cannot be a multiple of $g$. | Degree $r\ge8$ suffices for all bursts of span ≤8. A shifted $g$ itself is an undetected burst of span $r+1$, so this worst-case boundary is sharp for sufficiently long words. |
| Odd number of flips | $E(1)=1$ for odd weight. If $(x+1)$ divides $g$, every multiple of $g$ evaluates to zero at 1. | An $(x+1)$ factor detects all odd weights. Two-bit detection still depends on the order. |

Hamming distance counts differing positions between equal-length bit strings. In a linear code the minimum distance is the minimum weight of a nonzero codeword, since the XOR of two codewords is another codeword. $d_{\min}\ge3$ detects every weight-one and weight-two error. $d_{\min}\ge4$ also detects every weight-three error. A burst guarantee is separate because a burst can contain more than two flips. [Peterson & Brown, theorems 3–6](https://apt.cs.manchester.ac.uk/ftp/pub/amulet/papers/Peterson-Brown_61.pdf) · [Koopman & Chakravarty, DSN 2004](https://users.ece.cmu.edu/~koopman/roses/dsn04/koopman04_crc_poly_embedded.pdf)

### Why the minimum common width is 12 bits

The $n$ single-bit syndromes $1,x,\ldots,x^{n-1}\bmod g$ must all be nonzero and distinct. If two repeat, XOR those two positions and their syndromes cancel. There are only $2^r-1$ nonzero $r$-bit syndromes. Consequently

$$
n\le 2^r-1,\qquad r\ge\left\lceil\log_2(n+1)\right\rceil .
$$

At **$n=2048$**, an 11-bit CRC has only 2,047 usable syndromes. Twelve bits are necessary, and a primitive degree-12 generator of order 4,095 proves sufficiency. At **2,048 data bits before the CRC**, the codeword is $2048+r$ bits and the minimum is still 12. Width eight from the burst requirement alone misses the controlling constraint.

| Meaning of “up to 256 B” | Length used in the proof | Minimum justified by 1/2-bit and 8-bit burst conditions |
|---|---:|---|
| 256 B of protected codeword, including CRC | $n=2048$ | **12** |
| 256 B of data before CRC | $k=2048$ | **12** |
| Exactly 256 transmitted octets, one entire octet is an external delimiter | At most $n=2040$ protected bits if all remaining bits participate | **11 can suffice for that protected subset**. Delimiter faults still need their own argument. |
| Only actual traffic through 192 B plus ≤5 B framing | Even counting every octet gives $n\le1576$ | **11** suffices for a single CRC over a fixed protected word at this shorter envelope. |
| Actual short telemetry only | For example, $k=56$ for one header octet and six payload octets | **8** suffices with a suitable polynomial, including the burst requirement. |

This lower bound concerns a binary CRC acting alone over a full set of possible bit positions. Extra parity, independently coded headers or constrained wire alphabets change the code being analyzed. Selecting width 12 or 16 avoids spending the design margin on an interpretation of which delimiter bits to subtract. [Koopman's best-polynomial tables and notation](https://users.ece.cmu.edu/~koopman/crc/)

## 4. Choosing and independently checking a polynomial

**Irreducible** means there is no nontrivial factorization over $\mathrm{GF}(2)$. Reduction modulo an irreducible degree-$r$ polynomial gives the field with $2^r$ elements. Its nonzero multiplicative group has order $N=2^r-1$. **Primitive** additionally means the residue of $x$ has order exactly $N$. An irreducible polynomial can have a smaller order. A reducible polynomial with constant one still has a well-defined order for $x$, since $x$ is a unit in the quotient ring. This is how a reducible CRC such as CCITT-16 can outperform a primitive CRC on some error weights.

In the table, **full** includes the leading $x^r$ coefficient. **Normal mask** omits it, as used in an MSB-first left-shift update. Koopman's first hex value uses **implicit +1 notation**, equal to the full binary polynomial shifted right by one. Passing that value as a normal mask selects a different polynomial.

| Polynomial | Full / normal mask / Koopman | Order $t$ | Longest dataword with all pairs detected, $k=t-r$ | Use here |
|---|---|---:|---:|---|
| CRC-8, SAE J1850 polynomial | `11D / 1D / 8E` | 255 | 247 bits | Primitive. Good short-profile example. In a 256-bit codeword positions 0 and 255 already collide. |
| CRC-8, ATM polynomial | `107 / 07 / 83` | 127 | 119 bits | All odd weights and all pairs through $n=127$. A good six-byte choice if separately selected by a reliable format discriminator. |
| CRC-11F/3 | `BB7 / 3B7 / 5DB` | 2,047 | 2,036 bits | Fits actual 192-byte traffic. Positions 0 and 2,047 defeat it in a 256-byte protected codeword. |
| **CRC-12F/3** | **`130F / 30F / 987`** | **4,095** | **4,083 bits** | Recommended when the four saved bits carry class or other information. Koopman also gives HD ≥4 through 159 data bits. |
| **CCITT-16 polynomial** | **`11021 / 1021 / 8810`** | **32,767** | **32,751 bits** | Recommended for a conventional two-octet FCS. Has an $(x+1)$ factor and HD ≥4 throughout this assignment's envelope. |

A counterexample to “irreducible is enough for maximal period” is the AES modulus `0x11B`. It is irreducible but the residue of $x$ repeats after 51 steps. Likewise, a convenient CRC-12 label alone gives no guarantee of order 4,095. For example `0x180F` (full polynomial) has order 2,047. It fails on precisely the separation that makes CRC-11 too short. [Koopman's 8-bit](https://users.ece.cmu.edu/~koopman/crc/crc8.html), [11-bit](https://users.ece.cmu.edu/~koopman/crc/crc11.html), [12-bit](https://users.ece.cmu.edu/~koopman/crc/crc12.html) and [16-bit tables](https://users.ece.cmu.edu/~koopman/crc/crc16.html)

**A reproducible certificate for CRC-12F/3.** Its full polynomial is $g=x^{12}+x^9+x^8+x^3+x^2+x+1$. To compute $x^e\bmod g$, start with remainder 1. Repeat $e$ times: multiply the current remainder by $x$, and if the $x^{12}$ bit is set, XOR the full `0x130F`. Each resulting remainder fits in 12 bits. This is polynomial division by the same divisor on every step.

1. For the irreducibility test, $x^{2^{12}}\bmod g=x$. The distinct prime divisors of the **degree** 12 are 2 and 3. At exponents $2^{12/2}=64$ and $2^{12/3}=16$ the remainders are `EF6` and `5E1`. Taking the polynomial GCD of each remainder XOR `002` with $g$ gives 1. Together these establish irreducibility.
2. For primitivity, factor the **group order**, $4095=3^2\cdot5\cdot7\cdot13$. Test each **distinct prime divisor** once. At exponents $4095/3$, $4095/5$, $4095/7$, $4095/13$ the remainders are `437`, `C52`, `EF5`, `82E`. None equals 1, and $x^{4095}\bmod g=1$. Every proper divisor of 4,095 divides at least one of those four exponents, so the order is exactly 4,095.
3. For an independent check requiring no factorization, record the first positive exponent returning remainder 1. The recurrence above yields 4,095 for `0x130F` and 32,767 for `0x11021`. For the latter, $g=(x+1)(x^{15}+x^{14}+x^{13}+x^{12}+x^4+x^3+x^2+x+1)$, with a primitive degree-15 factor. This explains the period and odd-weight property together.

[Finite-field irreducibility test and Frobenius powers](https://flintlib.org/doc/algorithms/polynomials/irreducibility.html) · [Koopman's CRC selection notes](https://users.ece.cmu.edu/~koopman/crc/)

**Bit order and reproducibility.** Define the octets covered, byte order, bit order in each octet, CRC width, normal mask, initial state, reflection settings, final XOR, order of FCS bits on the wire and receiver residue. For a conventional example, CRC-16/XMODEM uses width 16, normal mask `1021`, init and xorout zero, refin/refout false. ASCII `123456789` gives `31C3`, transmitted `31 C3` in the MSB-first logical convention used in §8. The analogous zero-initialized MSB-first CRC-12F/3 calculation gives `D67`. CRC-16/KERMIT uses the same normal polynomial with reflected processing. `8408` is the bit-reversed 16-bit feedback mask for a right-shift implementation. These conventions matter even when the polynomial is identical. A bit permutation preserves Hamming weight. For example, flip bit 7 in one octet and bit 0 in the next. In an LSB-first data-bit stream these are adjacent. In an MSB-first representation of those same octets they occupy the first and sixteenth positions. The span changed from two to sixteen. For a physical-burst claim follow UART transmission order through encoding, data and FCS. [CRC parameter catalogue](https://reveng.sourceforge.io/crc-catalogue/all.htm) · [RFC 1662, transmission order](https://www.rfc-editor.org/rfc/rfc1662)

## 5. What the UART parity bit contributes

The hardware computes even parity across the eight data bits and the parity bit of **each individual character**. For unchanged character boundaries its syndrome is the XOR of the nine bit-error indicators. It flags exactly the odd-weight errors in that group. The STM32 example sets PE on a parity mismatch and has separate framing and overrun flags. A driver must associate errors with the current receive candidate for them to have protocol significance. [ST RM0451, USART parity checking, pp. 595–596](https://www.st.com/resource/en/reference_manual/rm0451-ultralowpower-stm32l0x0-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

| Fault model | What parity provides | What the protocol can claim |
|---|---|---|
| One data/parity bit flips after UART transmission, character alignment intact and PE acted on | The affected character fails parity. A parity-bit-only fault can reject otherwise correct data. | Additional physical-layer rejection. |
| Two flips in different parity groups | Both groups have odd syndromes. | Detected if the driver invalidates the candidate on either PE. |
| Two data bits flip in one octet | Even weight passes parity. For example, `00` becomes `03` with unchanged even parity. | A CRC with order >7 detects every such pair **if** these data bits map to a fixed protected byte. A data bit plus its parity bit also passes parity and leaves one data error for the CRC. |
| Up to two physical substitutions **only** in data/parity, intact alignment, fixed codeword, reliable error flags | Parity catches cross-character pairs. The remaining data error is one bit or confined to one octet. | Even a suitable CRC-8 can complete this *joint* guarantee on long fixed-boundary frames, with matching bit order. This narrower hardware model does not describe the harness. |
| Byte flipped in RAM, DMA buffer, codec or harness | No original parity bit reaches the checker. A transmitter can even generate correct parity on already-corrupted data. | The end-to-end code must stand on its own. `wire_decoder_feed(b)` has no parity/status argument. |
| Bad start/stop, dropped or inserted character, overrun or loss of sampling phase | A framing/overrun indication may be available. The resulting byte stream can change length or alignment. | Analyze loss and recovery at the framing level. A CRC distance theorem over substitutions does not prove detection of arbitrary insertions or deletions. |

For a physical burst of at most eight **bit times** confined to correctly sampled characters, deleting fixed UART overhead bits can only shorten the span of the remaining data errors in chronological order. A start/stop disturbance that changes character recognition violates that premise. Nor does a parity-preserving burst necessarily have small Hamming weight. The clean claim for the host API concerns the serialized eight data bits per octet. Physical UART fault handling is a separate, additional claim.

## 6. Framing mechanisms and worst-case overhead

Let $p$ be original payload octets, $m$ the octets passed to a stuffing operation, and $W$ the total octets returned by the standalone encoder. Overhead is always $W-p$. Optional opening/closing flags count when emitted. The worst input can be a payload, a check value or a header that happens to contain a reserved symbol.

| Mechanism | Quantitative cost | Worst case and synchronization consequence |
|---|---|---|
| Fixed-by-class, raw payload | A class/start octet plus CRC-16 costs 3 B for a known length. A separate length costs one more. | A lost length decision changes where the FCS is taken. A raw start byte can occur inside the payload. Restarting on every occurrence breaks valid data. |
| Length only or unescaped magic plus length | Constant cost, e.g. start + class + length + CRC-16 = 5 B. Coalescing start/class gives 4 B. | The candidate byte count is bounded if length is checked before use. A maximum countdown bounds **one attempted parse**. It does not bound acquisition of the correct phase in an arbitrary stream of overlapping plausible candidates. |
| Delimiter only | Typically one end octet, sometimes an additional opening octet. | All 256 byte values are legal payload. Without a transparency rule, putting that delimiter in a payload can terminate it early. A multi-byte marker alone has the same problem with its full pattern. |
| SLIP / PPP asynchronous escaping | If $e$ body bytes require escaping, an end-delimited custom record takes $m+e+1$ octets, $0\le e\le m$. Add one if an opening flag is sent. SLIP defines END/ESC and supplies no FCS. PPP HDLC-like octet stuffing also escapes the escape octet and can escape additional control values. | 192 copies of SLIP END or PPP FLAG already add **192 escape octets**. A data-dependent escaper can pass several harness patterns and still fail the all-content requirement. |
| HDLC-style bit stuffing | After every five consecutive ones insert a zero. For $b$ body bits, at most $\lfloor b/5\rfloor$ stuffed bits. Flags and any padding needed to pack the resulting stream into UART octets are extra. | 192 bytes of `FF` contain 1,536 consecutive ones and force at least 307 stuff bits, over 38 byte-equivalents before flags. A UART delivers octets. Software must define bit packing, pad removal and flag search across octets. Asynchronous PPP uses octet transparency. |
| Standard COBS plus one delimiter | For $0\le m<254$ the zero-free encoded body occupies exactly $m+1$ octets. With a delimiter, $m+2$. A safe bound for a common canonical encoder for larger $m$ is $m+\lfloor m/254\rfloor+1$ before the delimiter. State the convention for a final full 254-byte run. | A zero splits runs and is represented by a code byte. `00`, `FF` and adversarial mixtures have identical size at assignment lengths. With a leading **and** trailing zero, add another octet. Changed code bytes can change which octets decode as zeros. |
| Compact metadata | Three classes require two explicit bits. The normal profile has $1+9+193=203$ distinct (class,length) combinations, so a one-octet lookup code is possible. Three independently variable lengths 0–192 give $3\times193=579$ combinations and require ten bits if all pairs are encoded in an explicit fixed header. | A one-octet field split into two class bits and six length bits stops at 63. Length 192 needs an extension, an implicit length, an independent boundary, or a wider packed representation. Nibble-packing a CRC-12 makes two class bits fit in its two transmitted octets. |
| Quiet time / BREAK / a ninth data bit | Can supply a physical boundary in a system designed to expose it. The API has bytes only and UART is fixed to 8E1. | The host decoder cannot observe silence, an idle-line event, BREAK status or a programmable ninth data bit. A wall clock also cannot bound recovery through an indefinitely idle line. |

For a small COBS example, payload `11 00 22` encodes to `02 11 02 22` before the delimiter. Empty input encodes to `01`. Six zero bytes encode to seven `01` bytes. Six `FF` bytes encode to `07` followed by six `FF` bytes. The one-byte overhead comes from representing where every run ends, including the final run. [Cheshire & Baker, *Consistent Overhead Byte Stuffing*](https://www.stuartcheshire.org/papers/cobsforton.pdf) · [RFC 1055, SLIP](https://www.rfc-editor.org/rfc/rfc1055) · [RFC 1662, §§4–5](https://www.rfc-editor.org/rfc/rfc1662)

## 7. Candidate wire formats

The following are alternative architectures. The final column identifies the reason to choose or reject each one. The short case is ordinary six-byte telemetry. The long case is a 192-byte frame. An OK callback must deliver the original opaque data byte-for-byte, including zeros.

| Candidate | Short wire / long wire | Overhead | What the argument establishes |
|---|---:|---|---|
| A. Class-specific start, optional length, raw payload, CRC-16 | 9 / 196 B | 3 / 4 B | Lowest complexity and 140.6 µs short-frame timing slack. Correct distance on the intended codeword. False lengths and unescaped in-band starts defeat an unconditional boundary argument. |
| B. `COBS(class, payload, CRC16)` followed by zero | 11 / 197 B | 5 / 5 B | Constant size and clear end delimiter. Fits the first-bit interpretation with scheduling. Misses last-stop timing. Section 8 gives an actual single-bit wire collision even with unchanged boundaries. |
| C. Zero-free COBS payload, packed class and *wire-domain* CRC-12, trailing zero, extra opening zero on extended frames | 10 / 197 B | 4 / 5 B | Meets timing and overhead. Gives a proof for **every intact boundary**, including COBS code-byte faults that remain nonzero. A fabricated delimiter can deliver a wrong prefix (§8). |
| D. Independently checked length, zero-free body that is itself a CRC codeword | 10 / 197 B | 4 / 5 B | Constructive option for a **synchronized receiver and substitutions anywhere in one frame**, including marker and length. Also gives bounded recovery. Costs base conversion, two CRC widths, extra verification effort and potentially more dropped frames during recovery. |

**A. The raw reference design.** Use separate start values for normal telemetry, an extended form of telemetry, config and block. The short form implies six bytes. The other forms carry one explicit length byte. Cover the class/start and any length in the CRC. The short codeword can use CRC-16 just like the long one. The raw format saves the short length byte without weakening the CRC on the sampled values. For a meaningful raw-header variant, the nontelemetry budget also leaves one octet for an independent header check. A header CRC can protect routing and length before indexing into a payload. A separately specified acquisition rule must still distinguish genuine starts from payload bytes. [FAA report, §5.1](https://www.faa.gov/sites/faa.gov/files/aircraft/air_cert/design_approvals/air_software/TC-14-49.pdf)

**B. Conventional COBS.** Bound the candidate length, parse complete code blocks, then validate class, application length policy and FCS. The CRC in B is computed **before** COBS at the sender and **after** COBS decoding at the receiver. An exact endpoint and a correct decoded length still leave an error path through the transform. A leading zero on every standalone frame raises overhead to six bytes in this format. A solely trailing delimiter can sacrifice the first clean frame after non-delimited garbage and must be checked against the harness's 16/20 threshold. A simpler mixed-width variant could use a short CRC-8 on six-byte samples and CRC-16 on extended frames, costing four and five bytes of overhead respectively with the same one-octet class header. This saves one short-frame character but still requires a protected profile discriminator and a wire-level stuffing proof.

**C. Move the CRC to the transmitted representation.** Define $E=\operatorname{COBS}(P)$ and append two nonzero tag octets, then a zero terminator. For production telemetry length six, this is the whole frame. For every other (class,length), also send an opening zero to clear prefixed garbage. Consecutive zeros are empty boundaries. At reset accept a candidate beginning at the first octet. The tags have bit 7 fixed to one. In UART bit-0-first order, the other 14 positions contain class high bit, class low bit and the 12 remainder bits highest first. Calculate the zero-initialized CRC-12F/3 over all eight bits of each **transmitted** $E$ octet in UART order, then the two class bits. Receiver checks both fixed bits, class, checksum, candidate size and COBS syntax. Class 3 is reserved.

With fixed endpoints this leaves a true systematic codeword of $8(p+1)+2+12$ bits. For $p=192$, $n=1558$. Any flipped fixed tag bit is rejected. Removing those fixed bits from the chronological sequence preserves weight in the remaining bits and can only shorten the span of a burst. Validate the FCS before translating runs back to zeros. Every nonzero-to-nonzero change of a COBS code octet is covered in its actual wire position. A body octet changed **to zero** can alter the endpoint, as §8 demonstrates.

For C the largest nonzero candidate is $193+2=195$ bytes. On the 196th consecutive nonzero byte, flag overflow once and discard until zero. An intact zero always ends this state. Once clean frames resume, a boundary occurs within **197 received bytes**, and a complete subsequent clean frame ends within **394** from an arbitrary entry point. An already observed opening zero of an intact extended frame suffices to receive that frame. These bounds count arriving bytes. Pure unlimited garbage can contain no true frame, so the time to deliver one is unbounded.

### D. A constructive option if the interviewer means every wire bit

This design shows that the nominal 1 ms, five-byte cap and strict per-frame substitution guarantees need not conflict. It is intentionally more involved than A–C. It supplies positive guarantees under an explicitly testable model and a reference point for deciding how much complexity to defend.

**Wire layout.** Use one leading `00`, a two-octet independently protected header and a known-length body. All subsequent header and body octets are nonzero. For the algebra below write every mathematical octet in chronological, MSB-first order. On a bit-0-first UART, emit the bit-reversal of each mathematical octet. This preserves zero/nonzero values and makes the polynomial bit order agree with the order on the line. The hex examples in §8 for D are actual UART octets.

| Group | Definition | Length |
|---|---|---:|
| Header | Mathematical octet $h$, then its CRC-8 with normal mask `1D`, zero init/final XOR. Long frame uses $h=p+1$ for $0\le p\le192$. Short telemetry uses $h=254$ or $255$ to carry the most significant payload bit. | 2 B after the initial zero |
| Short telemetry body | Encodes the remaining 47 payload bits as five nonzero base-255 digit octets, one nonzero choice octet and its CRC-8 over the six octets. | 7 B, hence **10 B total** |
| Long body, all three classes | Encodes class and payload in $p$ nonzero base-255 digit octets and two final octets carrying four selectable bits and CRC-12F/3. | $p+2$ B, hence **$p+5$ total** |

For the normal traffic, C and D give the same concrete byte counts. All four harness content patterns and every other payload have these sizes.

| Class | Payload in normal use | Overhead | Total wire length | Nominal wire time |
|---|---:|---:|---:|---:|
| Telemetry sample | 6 B | 4 B | 10 B | 0.955 ms |
| Configuration | 4–12 B | 5 B | 9–17 B | 0.859–1.623 ms |
| Diagnostic block | 0–192 B | 5 B | 5–197 B | 0.477–18.811 ms |

**Why the body fits for every payload.** Interpret an arbitrary $p$-byte payload as a big-endian unsigned integer $P$, preserving its length and leading zeros. For a long frame set $U=c\,256^p+P$ for class $c=0,1,2$. Divide $U$ by $255^p$. Store its remainder using exactly $p$ base-255 digits, most significant first, mapping digits $0\ldots254$ to octets $1\ldots255$. The quotient $q$ is at most **6** for $p\le192$, since its maximum is $\lfloor(3\cdot256^p-1)/255^p\rfloor$.

To transmit $q$, try the 16 four-bit values $s=0\ldots15$ in order. Append $s$ to the digit bits, calculate the 12-bit remainder, and form the two octets $s$ followed by that remainder. Discard choices with a zero octet and transmit the **zero-indexed $q$th** remaining choice. This is equivalent to choosing a valid CRC codeword to carry the quotient. With a fixed digit prefix the last eight CRC bits differ between any two choices. For zero prefix the 16 low-byte syndromes in order are `00 0F 1E 11 3C 33 22 2D 77 78 69 66 4B 44 55 5A`, obtained by dividing $s\,x^{12}$ by `130F`. A fixed prefix XORs the same offset into each. Hence at most one choice gives a zero final octet. At most one other choice gives a zero preceding octet, since its high nibble is $s$. **At least 14 choices exist for at most seven quotient values.** This includes $p=0$, where $U$ is just the class.

For short telemetry, the header carries one payload bit. Divide the remaining 47-bit integer by $255^5$. Store five digits by the same rule. The quotient ranges from 0 to **130**. Select its zero-indexed entry among choices $s=1\ldots255$ for which the single CRC-8 octet over the five digits and $s$ is nonzero. At most one choice is excluded because multiplication by $x^8$ is invertible modulo the CRC-8 generator. There are at least 254 choices. The receiver recovers the choice index and reverses the radix conversion. Check the reconstructed range and reject unused representations, including long-form six-byte telemetry if the short form is canonical.

**Why the checks cover the wire.** The 16 header bits form a CRC-8 codeword with order 255, distance ≥3 at this length and guaranteed burst span eight. A valid header octet is nonzero and its check octet is also nonzero by invertibility. The body is a separate fixed-position CRC codeword already in its transmitted representation. Short body length is 56 bits, below 255. Long body length is $8(p+2)\le1552$ bits, below 4,095. Any one or two bit substitutions inside a fixed group, or any nonempty burst of span ≤8 there, fails its check. If the fault crosses the header/body boundary, each nonempty piece is a detectable error in its own group. Canonical and range checks can reject additional patterns. The parser must **never restart on a zero inside a committed body**. It records the error and consumes the announced body length.

**Protecting the start decision.** Assume an expected frame boundary at reset or immediately after the previous known-length candidate. Let $W=197$ be the maximum size. The following conservative recovery rules form part of the proof.

1. If an expected start byte is zero, read exactly two header octets. An invalid header means the length is unknown. Suppress further candidates for **$W-3=194$** more received bytes, then hunt for the next zero. This covers the entire possible remainder of the damaged frame.
2. If the expected zero instead has exactly one set bit, a second independent bit flip could have manufactured a zero anywhere else in that frame. Suppress the next **$W-1=196$** octets before hunting. If it has two or more set bits, a two-substitution fault has exhausted its budget in the marker itself. A burst of span at most eight that touches this marker can also touch the immediately following octet. Skip **one** further octet, then hunt. All subsequent bytes of that damaged frame are nonzero under either fault model.
3. After a valid header, consume exactly the announced body, validate it, and expect a fresh marker at the next byte. In hunt mode skip nonzero bytes. In a clean stream the only zero is an actual start. A malformed body yields no OK. A bounded counter is sufficient in either skip state.

A start found during a hunt is tentative. In that state, a bad header returns to hunting immediately, retaining its last octet as a new possible start if zero. A zero inside a tentative body abandons that candidate and begins a new tentative header. A bad tentative body returns to hunting. A complete valid frame establishes the expected boundary for the next frame. The long suppression intervals apply to an **expected** header or marker. During acquisition, trusting every zero found in garbage makes recovery unnecessarily slow, as the seed-7 experiment demonstrates.

The suppression intervals prevent a second flip from forging a start inside an arbitrary payload after the header/marker has already been damaged. Costs include discarding clean traffic after an ambiguous header. A decision to reject occurs immediately on a bad marker, after three bytes on a bad header, and by **197 bytes from start** on a body error. From an arbitrary parser state at the end of garbage a conservative delivery bound is **$4W=788$ arriving clean bytes**, assuming back-to-back valid frames. At worst an old candidate finishes (≤$W$), the parser skips a damaged-marker interval (≤$W$), hunts to the next true start (≤$W$), then receives that frame (≤$W$). From an already aligned clean start the bound is just $W$. Board idle time does not consume any byte budget.

This establishes **no erroneous OK from a synchronized frame struck by one substitution, two substitutions or a burst of span ≤8 anywhere in that frame**, followed by clean traffic. The same proof applies to an isolated frame after reset. A burst that ends in a following frame or two independent errors in different frames requires its own stream-level scope, particularly if the receiver has entered acquisition mode. Arbitrary garbage that already equals a valid encoded frame is indistinguishable from that frame. Unlimited errors, character loss and false callbacks during arbitrary noise have different specifications.

**256-byte interpretation.** To exercise the full 256-byte *wire-frame* envelope, the same allocation can admit long lengths up to 251 ($h\le252$), leaving 254 and 255 for short telemetry. The largest quotient becomes **8**, still below 14. The maximum protected body becomes 2,024 bits. Increase $W$ to 256 and the skip bounds with it. If 256 B means *data* rather than total frame and actual transport support for 256 data bytes is requested, the CRC-12 still has sufficient order but the header map needs expansion. The main experiments use the 192-byte payload cap. A separate extended-profile check round-tripped 193-, 250- and 251-byte payloads for all three classes and four content patterns, including twelve 256-byte wire frames.

**Firmware cost.** Base conversion by repeated small-radix division or multiply-add is $O(p^2)$ elementary digit operations with a simple in-place implementation. At $p=192$ that is tens of thousands of small operations. The 16 long trailer choices can reuse the prefix remainder and a precomputed four-bit contribution. Short encoding has a fixed five-digit conversion and its excluded choice can be skipped directly. Precompute long transmissions before admitting them to the UART. Measure the short path, feeding deadline and stack on the intended MCU. The polynomial and counting proofs give no CPU time measurement. I would choose this design only when the stronger wire claim justifies this cost.

## 8. Counterexamples and independent numerical experiments

### A. A valid CRC on the wrong length

Use a raw block with start/class `02`, one length octet and CRC-16/XMODEM over start, length and payload. The complete valid frame is

`02 04 66 62 A5 5A 90 32`.

Flip the length octet from `04` to `00`. The next two octets now appear to be the FCS for an empty block, and **CRC-16/XMODEM of `02 00` is exactly `6662`**. A receiver that trusts length and delivers on the apparent FCS emits a valid-looking empty block. The original FCS `9032` is never consulted for that decision. The payload was chosen deliberately. Including the length in the final CRC does not solve this framing failure. [FAA report, §5.1 and Figure 7](https://www.faa.gov/sites/faa.gov/files/aircraft/air_cert/design_approvals/air_software/TC-14-49.pdf)

### B. One COBS bit changes ten decoded bits and leaves CRC-16 valid

This is a fixed-boundary counterexample for B, found by searching zero-rich block payloads for a COBS code-byte mutation. It is reproducible solely from the following bytes. The uncorrupted wire frame, including its final zero, is

```text
08 02 0B 0B 18 18 02 0A 02 0A 04 0B 05 20 02 0A
09 07 02 20 07 10 18 05 20 13 0C 09 18 03 0B 04
08 20 18 0A 0B 02 04 03 18 20 02 01 03 20 06 05
18 0B B3 E3 00
```

1. COBS-decode the 52 nonzero octets. The 51-byte result contains class `02`, 48 payload bytes and FCS `B3 E3`. CRC-16/XMODEM over all 51 octets has remainder zero.
2. At **zero-based wire offset 16**, the first octet on the second line, change **`09` to `0B`** by XORing `02`. No delimiter changes.
3. COBS-decode again. The length, class and FCS are identical. In the decoded record, offsets 24, 26, 35, 43 change from `00→13`, `09→00`, `0B→00`, `00→03` respectively. These four octets contain ten flipped bits. The remainder is again zero.

Both payloads are valid 48-byte diagnostic blocks. A one-bit wire mutation can therefore cause a wrong OK under an ordinary decoder even if it checks the exact decoded length, class, COBS syntax and CRC-16. The CRC proof remains correct for decoded substitutions of weight one and two. The transformation changed the error weight. The FAA discusses the corresponding interaction for bit stuffing. [FAA report, §5.2](https://www.faa.gov/sites/faa.gov/files/aircraft/air_cert/design_approvals/air_software/TC-14-49.pdf)

### C. Checking the encoded octets still leaves a boundary fault

In candidate C the six-byte telemetry payload `11 22 33 44 55 01` gives the completed wire frame `07 11 22 33 44 55 01 80 B3 00`. Construct a valid extended diagnostic block as follows. Its COBS-encoded payload $E$ is `07 11 22 33 44 55 01 80 B3 01` followed by **125 copies of `33`**. This 135-byte string is well-formed COBS, encoding a legal 134-byte payload. The outer frame is an opening zero, $E$, tags `D5 EE`, then zero. Now flip the final `01` of the displayed ten-byte prefix of $E$ to `00`. The receiver sees the complete valid short telemetry frame above and delivers it. It has already reported the wrong class and data before it learns what happened to the remaining bytes.

This witness also defeats a claim based only on low false-accept probability. The transmitted byte sequence is legal and a specific single flip suffices. Choosing a longer CRC without protecting the early termination decision does not remove this mechanism.

### D. What the independent model measured

The research model used integer polynomial remainders, byte-wise COBS run parsing and a separate receiver for D. Fault trials checked for **any OK callback** on an isolated corrupted encoding. The 36-byte input was the harness pattern $P_i=(37i+11)\bmod256$. Bit indices use UART data bit 0 first. For each burst span from one through eight, the sweep fixed both endpoints, enumerated all interior masks and moved the burst over all possible positions. Counts across the three fault columns overlap. The model operates on mathematical codewords and byte streams. Target execution time, stack and compiler behavior require a compiled implementation.

| Experiment | Single bits | Distinct pairs | All bursts of span ≤8 | Erroneous OKs |
|---|---:|---:|---:|---:|
| C, one 41-octet extended telemetry frame | 328 | 53,628 | 41,215 | 0 in each sweep |
| D, one 41-octet extended telemetry frame | 328 | 53,628 | 41,215 | 0 in each sweep |
| D, one 10-octet all-zero telemetry sample | 80 | 3,160 | 9,471 | 0 in each sweep |

The freshly constructed payload for C above fails despite C passing the entire 41-byte experiment. That is the practical difference between an exhaustive sweep **on one dataword** and a proof **on all datawords**. For a fixed linear CRC the syndrome argument covers every dataword. A complete stream parser can be data dependent.

| Additional check | Measured result |
|---|---|
| D, all three classes × all 193 lengths × four content modes | **2,316/2,316** round-trips with exact class, bytes and overhead. Modes were the harness ramp, all zero, all FF and repeating 00/55/AA/7D. |
| D, byte vectors for interoperability | Six zero telemetry bytes → `00 7F 9B 80 80 80 80 80 80 F6`. Empty diagnostic block → `00 80 B8 AC 88`. Each includes its starting zero and completes on its last body byte. |
| C, five supplied garbage prefixes then four frames per prefix | **4, 4, 4, 4, 4** received. Removing the extra opening zero from each extended frame gave **3, 3, 3, 3, 3** on the same prefixes. |
| D, same five prefixes, then seed-7 local C-library noise | **3, 4, 4, 4, 4** received, or **19/20**. After the 100,000-byte noise sequence, **3/3** clean suffix frames were recovered. |
| D, rejected recovery strategy | Treating every apparent header encountered during garbage as trusted triggered the long suppression interval too often. It recovered only **1/3** after the same seed-7 noise. The reported D results use the distinction between an expected header and a tentative header in hunt mode (§7). |

**Probability belongs to a declared distribution.** If the syndrome is uniformly distributed, a random candidate has probability $2^{-r}$ of equaling a prescribed CRC residue. Actual corruptions, delimiter selection, parser acceptance, structured payloads and excluded error weights generally violate that premise. For a uniform nonzero error vector of fixed length $n$, the exact invisible fraction of a full linear CRC code is $(2^{n-r}-1)/(2^n-1)$. For uniformly chosen burst **interiors**, a burst of span $r+1$ has precisely one invisible shape out of $2^{r-1}$. For span greater than $r+1$ the invisible fraction is $2^{-r}$. These are distributional statements. Guaranteed error classes have undetected fraction zero, and a deliberately selected invisible pattern always evades the particular check. At 2,048 bits there are **2,096,128** unordered pairs. Even 20,000 distinct successful trials could not enumerate them all. [Peterson & Brown, theorem 6](https://apt.cs.manchester.ac.uk/ftp/pub/amulet/papers/Peterson-Brown_61.pdf) · [Koopman & Chakravarty](https://users.ece.cmu.edu/~koopman/roses/dsn04/koopman04_crc_poly_embedded.pdf)

## 9. Resource budget and decision criteria

| Candidate | Decoder storage estimate for the normal envelope | Work and recovery trade-off |
|---|---|---|
| A, raw | One 192-byte payload array plus counters, CRC and callback context. | Streaming CRC, bounded work per byte. A definite wrong-length candidate can expire within 196 bytes. Universal phase recovery requires an additional mechanism. |
| B/C, COBS | C can hold 195 nonzero candidate bytes and decode in place. Even a separate 192-byte payload buffer gives 387 bytes before metadata. B can similarly bound the received nonzero portion at 196 bytes. | Incremental CRC and bounded COBS work. If decoding on the terminator, one call may do up to a frame's work. For a simple trailing-delimited implementation, boundary ≤197 clean bytes, next complete clean frame ≤394. |
| D, checked header and body | For $p\le192$, an example layout reserves 194 bytes for the body, 193 bytes for a base-256 magnitude including the class/carry, and 32 bytes for state, counters, CRC and 32-bit callback/context pointers. **419 bytes** before any additional stack or padding. | A loop count bounded by 192 is finite yet could miss an RX service deadline. Carry out multiply-add incrementally per digit or schedule bounded work with sufficient ingress buffering. Compare this with the 95.486 µs inter-character time. Conservative recovery can cost several intact samples. |

These are storage **budgets**. Check the actual decoder object's size, temporary storage, reentrancy rules and compiler stack usage. In the D estimate the receiver can reuse the magnitude buffer for the callback and compute the final choice index by iteration. Allocating a second large magnitude, a 256-entry RAM lookup table or multiple encoded-frame copies changes the estimate. A CRC-16 byte table alone costs 512 bytes if placed in RAM. Bitwise evaluation or a read-only table in flash avoids that cost. Account separately for the encoder workspace, application queues, ISR stack and DMA buffers within the whole-MCU 8 kB. For the 251-byte extension, use an in-place conversion or recalculate the 512-byte limit. No ABI size, cycle count or memory high-water mark was measured.

**API consequences.** A completed failed checksum can be reported as WIRE_BAD_CHECK, an impossible declared length as WIRE_BAD_LEN and a candidate exceeding storage as WIRE_OVERFLOW. A partial candidate interrupted by a recognized boundary can be reported as WIRE_TRUNCATED. Supply a null payload on rejected callbacks as specified in the header. Mere silence cannot complete a truncated candidate through this byte-only API. On arbitrary garbage the decoder can discard or wait in a finite state while each feed call returns. The short and long D sizes are known from class and payload length before any output write, so even an output buffer one byte too small can be rejected without a partial write.

### What I would defend in the interview

1. **The acquisition deadline and the overhead cap answer different questions.** The former refers to a six-byte telemetry sample. I would choose the last stop bit as the conservative measurable endpoint, reserve the UART across acquisition, and show both the 45.139 µs start budget and the 234.375 µs intersample margin with a maximum diagnostic block.
2. **Polynomial selection starts with the maximum protected separation.** For a single 2,048-bit word, twelve bits are necessary and sufficient. I would take CRC-16/`0x1021` when two entire octets are available. CRC-12F/3 earns its extra packing work when its four free bits carry information. A short frame can use a narrower CRC if the receiver's choice of frame length and CRC width is independently protected.
3. **Choose the framing architecture from the fault contract.** For an application-record fault contract, A is the clearest low-cost reference if acquisition of packet boundaries is separately supplied or justified. For a claim over every wire octet, A, B and C have identifiable weaknesses. D is an in-budget construction for synchronized per-frame substitutions and subsequent clean recovery, developed here as a research alternative. Its stronger guarantee costs CPU, parser states and recovery time. I would present that cost explicitly before committing the firmware to it.
4. **Agree on what “detection” and “recovery” mean.** I would ask whether an erased frame is acceptable, whether false OKs during unrestricted garbage count, whether the 256 B covers the FCS and delimiter, and whether the examiner expects class validation at the transport or application layer. The first true marker, decision on a candidate and first correct callback each have different bounds. A one-way link has no retransmission guarantee. Detecting a whole frame that simply never arrived would require further information such as a sequence number or timing contract.
5. **Keep the evidence at its proper level.** The algebra establishes code distances and the byte-count bounds. The byte-stream model establishes the reported test observations and supplies concrete failure vectors. The unchanged official harness, target RAM accounting and acquisition-to-UART timing measurements belong to the implementation phase.

### Primary sources

- W. W. Peterson and D. T. Brown, “Cyclic Codes for Error Detection,” *Proceedings of the IRE*, 49(1), 228–235, 1961. Polynomial divisibility, separation and burst theorems. [DOI](https://doi.org/10.1109/JRPROC.1961.287814)
- Philip Koopman and Tridib Chakravarty, “Cyclic Redundancy Code (CRC) Polynomial Selection for Embedded Networks,” DSN, 2004. Length-specific distance profiles and the distinction between dataword and codeword length. [Authors' preprint](https://users.ece.cmu.edu/~koopman/roses/dsn04/koopman04_crc_poly_embedded.pdf)
- Philip Koopman, CMU, *Best CRC Polynomials* and *CRC Polynomial Zoo*. Exact polynomial notation, primitive and odd-weight flags, and dataword length limits. [Tables and notation](https://users.ece.cmu.edu/~koopman/crc/)
- FAA, DOT/FAA/TC-14/49, *Selection of Cyclic Redundancy Code and Checksum Algorithms to Ensure Critical Data Integrity*, 2015, §§5.1–5.2. Length corruption and interactions between stuffing and the FCS. [Technical report](https://www.faa.gov/sites/faa.gov/files/aircraft/air_cert/design_approvals/air_software/TC-14-49.pdf)
- Stuart Cheshire and Mary Baker, “Consistent Overhead Byte Stuffing,” SIGCOMM 1997 and extended *IEEE/ACM Transactions on Networking* paper, 1999. Transparency, short-packet behavior, worst-case expansion and radix-based alternatives. [SIGCOMM paper](https://conferences.sigcomm.org/sigcomm/1997/papers/p062.pdf) · [Extended paper](https://www.stuartcheshire.org/papers/cobsforton.pdf)
- J. Romkey, RFC 1055, 1988, and W. Simpson, RFC 1662, 1994. SLIP END/ESC, PPP octet stuffing, HDLC-like bit stuffing and idle/flag conventions. [RFC 1055](https://www.rfc-editor.org/rfc/rfc1055) · [RFC 1662](https://www.rfc-editor.org/rfc/rfc1662)
- STMicroelectronics, RM0451, USART chapter. Physical parity generation, checking and error flags. [Reference manual](https://www.st.com/resource/en/reference_manual/rm0451-ultralowpower-stm32l0x0-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)
