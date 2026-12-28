## μChaoSys

![0KVM](docs/zero-entropy-virtual-machine.jpg)

- &nbsp;Click on the button to know how to &nbsp;[![Sponsor me](https://img.shields.io/badge/Sponsor-%E2%9D%A4-ff69b4?style=flat&logo=github)](https://github.com/sponsors/robang74)&nbsp; this project and get in touch with me.

- **`(c)`** 2026 – Roberto A. Foglietta &lt;roberto.foglietta@gmail.com&gt;, CC BY-NC-ND 4.0

> [!NOTE]
>
> **The `glib` branch should be considered broken until this notice remains**
>
> - `make [deepclean] sources toolchain glib qemu runqemu`
> 
> About the default branch is useful to note that the kernel can be compiled with the native toolchain which is also the best choice in terms of performance as long as the kernel runs on the same hardware and in passtrough mode. For portability, it can be compiled for `-march=x86-64-v3`. The same about the custom qemu: patch & compile. In fact, this was the way in which the initial artifacts were built.
>
> The only component that it is useful to have compiled with the musl, is Busybox. And it can be compiled with the x86_64-linux-musl toolchain that comes with Ubuntu, like it was at the beginning. For reprehensibility, the container approach shown for [umkaos32](kdev/umkaos32.md] is the fasted way to go, also for the entire project (w/ Alpine for musl). Essentially, the choice of `musl-cross-make` is an over-complication typical of the **old times** before containerization.
>
> Currently the correct approach to compile the whole system seems to follow three stages: 1. building the `xgcc` for the host-target cross-compilation, 2. build the toolchain as `musl-cross-make`does. And an additional 3rd step in which `libglib.a` is built and integrated in the toolchain in a way the custom qemu can be compiled statically against it. Size and performances are almost identical, anyway.

### Index

[Presentation](#%CE%BCchaos-minimal-linux-qemu-bootable-system) &middot; [Abstract](#Abstract) &middot; [Configuration](#Configuration) &middot; [Quick Start](#quick-start) &middot; [Information](Information) &middot; [Components](Components) &middot; [Micro Qemu](#hacked-%CE%BC-qemu) &middot; [Musl Build](#building-system) &middot; [License](#License)

---

### First start

```sh
# sudo apt install git build-essential make cmake \
# gcc g++ nasm meson flex pkg-config libglib2.0-dev \
# bison python3-venv python3-pip libelf-dev \
# libslirp-dev zlib1g-dev texi2html python3

git clone https://github.com/robang74/uchaosys.git
cd uchaosys && make sources buildall runqemu
# To exit from inside the VM: qq + enter
```

### Index

[Presentation](#%CE%BCchaos-minimal-linux-qemu-bootable-system) &middot; [Abstract](#Abstract) &middot; [Configuration](#Configuration) &middot; [Quick Start](#quick-start) &middot; [Information](Information) &middot; [Components](Components) &middot; [Micro Qemu](#hacked-%CE%BC-qemu) &middot; [Musl Build](#building-system) &middot; [License](#License)

---

### First start

```sh
# sudo apt install git build-essential make cmake \
# gcc g++ nasm meson flex pkg-config libglib2.0-dev \
# bison python3-venv python3-pip libelf-dev ninja-build \
# libslirp-dev zlib1g-dev texi2html python3 wget curl

git clone https://github.com/robang74/uchaosys.git
cd uchaosys && make sources buildall runqemu
# To exit from inside the VM: qq + enter
```

### Tests passed

The ELF32 static linked 5KB self-extracting executable-binary MurMur3-plain `umkaos32` is the *weakest-by-design* RNG of the uChaoSys' family due to the fact that it computes using 32-bit integers even on 64-bit systems. Despite this, running as monolitic-process single-thread RNG, it passes PractRand `stdin64` 256GB (above 2^38 is *yet-untested*, when usually an "*academic*" non-cryptographic PRNG fails before 256MB) and the NIST Statistical Test Suite `{ s:8K, b:8M }` 32GB full 15-tests (while 125MB is the minimum required). A [results](kdev/nist-sts-umkaos32.txt) instance and its [interpretation](https://github.com/robang74/uchaosys/commit/99110d114fa317779d131cb452c6d7891deb3142) are available as a reference.

> [!WARNING]
>
> Despite `umkaos`/`32` is such a great RNG ─ its output analysis helped to spot on a *yet-to-confirm* [mistake](https://github.com/robang74/nist-sts/commit/29b654c7e68bbfa317815df19815ad61b6990d15) in a well-known NIST STS implementation ─ up to [v0.74](https://github.com/robang74/uchaosys/tree/v074) includes { possibly, at least, *yet-to-debug*, and *easy-to-fix*, but relevant } **one** mistake (potentially affecting the MurMur3-tables extended version) that makes it **NOT** immediately AS-IS eligible for NIST certification, in all its configurable implementations, at least.

**In short**

uChaos as paradigm shift, is solid but it as TRNG implementation can be fallible, obviously, like every human activities. Fortunately, it is fixable, as well. In fact, the **v0.75** aims to fix the marginal issues and expand the RNG implementations by compile time definitions. Here "marginal" should be intended that they did not prevent to pass the most challenging tests. For example, take a look to the [joke](https://github.com/robang74/uchaosys/blob/v075/jokes/mm3h-some-interesting-proprierties.png) about dropping by purpose half of entropy and still pass the tests, just to have an idea about **how** rating the minimal entropy required for functioning.

---

![diagram](docs/deterministic-in-out-but-jittering-in-time.png)

---

### Abstract

uChaoSys is a minimal Linux system (2MB) running by a size-reduced musl-glib static-linked qemu (7.5MB, 2.55MB in [uzp](https://github.com/robang74/gzcmd.sh#uzpexec)) and cpu/ram jittering randomness init of Linux CRNG for a faster and safer boot (0.1s). The full binary snapshot is a self-sufficient and self-running system. United with sources and documentation (0.7MB) is an embedded Linux course including kernel internals/module basics that can be delivered in a 6MB tarball archive including static-linked PractRand `RNG_test` (0.9MB uzp).

From the perspective of an elastic cloud infrastructure, light VM quickly booting is a must-to-have to scale up-down quickly. For a quick boot, the entropy-based RNG is another must-to-have, but it challenges the paradigm of entropy scarcity. Decoherence among instances and events requires good randomness, as well. uChaoSys faces all these three challenges at once. Plus, it offers a total deterministic VM (aka 0°K) to test the limit of the assumptions (falsification) and the functioning of the paradigm shift implementation (performance).

Digital binary `0`/`1` removes analog noise from the representation (values), and creates Turing deterministic machines: an input generates always the same output. However, this elaboration doesn't happen in the void. Elaboration requires an elaborator. Some CPUs are relatively simple, imagine a Z80 or a C64, and execute assembly code directly without an operative system. With the introduction of networking and operating systems, chaos started to emerge as an observable phenomenon  (latency and jitter) as NTP v1 to v3 development (1988-1994) showed up.

Modern CPUs and schedulers recreate the same conditions NTP addressed. Modern elaborators remain I/O deterministic but internally aren't anymore deterministic but intrinsically [chaotic](https://youtube.com/shorts/iK9SIRF48OM), and the jittering which isn't a novelty, is the observable effect. The novelty is the paradigm shift, and how to recreate a totally deterministic elaborator from which entropy cannot be extracted. This project presents it as a "synthetic" (totally software emulated) "0°K VM" (zero kelvin degrees VM) as a metaphor of cryogenics zero entropy.

* Stochastic chaos extraction by jittering, in principle: `∃ ( y = f (x, ∆T) deterministic, ∆T finite ) ⇒ {y, δt} = f* (x, ⟨∆T⟩ ± δt)` where `δt` is chaotic, in terms of stochastic noise, when `f` runs on an intrinsically complex real-world elaborator and `f*` is the chaos extractor which measures `∆T`, the elapsed time, and discards `y`.
* Conversely, in a pure synthetic machine (0°K VM), the stochastic component is absent and the nature of the chaos is merely deterministic. The action "*to extract*" entropy by `f*` is an abstract concept. In practice, it is about conducting stochastic noise to feed a random number generator (RNG) by filtering out the `⟨∆T⟩` average latency.
* In principle, `f` and `f*` are abstract functions. A more sophisticated notation would represent their arguments and outputs as vectors. In practice, `f*` operates on a sequence of events where `⟨∆T⟩ = g(t)` is implemented by a tiny bucket that accumulates contributions and, as an electric capacitor, progressively blends out the oldest ones.

The complementary component is an algorithm (a software, in its implementation) which can extract entropy by jittering doing almost nothing rather than rescheduling and converting it into a white noise which is encoded in binary as a random numbers sequence. It returns to be deterministic when running into a 0°K VM which by construction is an artifact totally unrealistic to find in production. This entropy-based RNG can be extracted by the testing system (5MB) and compiled as a standalone (5KB), and still working in the wild.

The most shocking part is that nothing grants the min-entropy available to an adversary-aware cryptographic system. Which is what security wishes to have as a degree of confidence. it is a property of a probability distribution, not directly measurable without infinite observations. NIST is unusually explicit about this: SP 800-90B acknowledges that their entropy estimations rely on statistical assumptions (see [sts](https://github.com/robang74/nist-sts/blob/uchaosys/README.md#the-nist-statistical-test-suite) and [sts-ng](https://github.com/robang74/nist-sts-ng/blob/uchaosys/README.md#updates)), which cannot be replaced by an in-depth analysis. Therefore, it is an assessment and the related certification is based on the documentation provided, not facts.

The Rubini & Foglietta's [thesis](https://github.com/robang74/working-in-progress/blob/main/pdf/2007-07-30-Tesi_Foglietta-051a.pdf) (2007) on latency and jitter in RTAI / RTNet already presents a mathematical and a computational model of the phenomenon, including a method for separating the causal components (on timings scale) and an independent measurement system. The same physics, but applied to CPU/RAM and with the opposite goal, supports uChaoSys. Which utilises that variability to extract entropy, and simultaneously demonstrating that, by eliminating the conditions that generate that variability, the RNG returns deterministic: chaos is not created, it is observed.

Finally, when all the { CPU, RAM, IRQ } subsystems are intrinsically deterministic in time response, and those subsystems remains deterministic even when coupled among them, whatever they are absolutely deterministic or deterministic because the internal time resolution available by software isn't sufficient to observe jittering, then uChaoSys approach (an TRNG without any other hardware than the system itself) cannot not provide a stochastic RNG but just a pseudo RNG. Which is exactly what happens in 0°K VM. In short, uChaoSys cannot create stochastic chaos, and it is not even supposed to do it but leverage it when it exists, exfiltrating it by jittering.

### Whitening hash

As non-cryptographic whitening hash, [MurMur3](https://github.com/aappleby/smhasher/wiki/MurmurHash3) has been chosen for five key-properties:
- **overall fast**, also in 32-bit [computation](https://github.com/aappleby/smhasher/wiki/MurmurHash3#bulk-speed-test-hashing-an-8-byte-aligned-256k-block), it stands up;
- **well know**, [implementation](https://github.com/aappleby/smhasher/blob/master/src/MurmurHash3.cpp) know-how is common (2008 concept);
- **simplicity**, very [compact](https://github.com/robang74/busybox/blob/uchaosys/patches/0012-shell-random.c-current-PRNG-requires-a-whitening-has.patch) and inspectable coding, in its original form;
- **avalanche**, even if not mathematically proved [randomly](https://softwareengineering.stackexchange.com/questions/49550/which-hashing-algorithm-is-best-for-uniqueness-and-speed#Randomnessification) spreading garantee (see [1711.08797 v1](https://arxiv.org/abs/1711.08797));
- **mutable**, based on *magic constants* can be [adapted](https://github.com/robang74/uchaosys/blob/v074/kdev/uchaos_dev.h#L238) to work with [tables](https://github.com/robang74/uchaosys/blob/v074/kdev/uchaos_seq.c#L135) (as `umkaos`/`32` does).

About *mutable* vs *magic constants*, the latter is just a lucky cherry-picking among a larger set of numbers for which avalanche distribution can be proven (*hypothesis*) and the 4-word sequences with bit-setting `{ 5, 4, 3, 4 }` which is 1-words addressable maintaining the neutral `1/2` ratio of `0`/`1` bit frequency (Hamming-weight neutrality invariant; moreover, discarding bytes with a `≥3`-bit cluster (`000`/`111`) enforces an identical 4-bit length limit on words by construction) are just a subset of a group (*a cyclic ring*) of admissible constant-pairs that can be defined analytically and therefore support an analytical proof to establish a measure of the MurMur3-extended randomness.

The hypothesis serves as a starting point for an analytical proof that, eventually, can claim: when a bit-stream containing some stochastic entropy (α-ratio) is processed by a cyclic-ring extendd Murmur3, the output is more or equally uniformly distributed (β-ratio, β ≥ α) than the input. In statistic terms proving that the hash does not degrade stochastic randomness to a degree for which could be γ-sigmas detectable (aka the minimum sequence length required to falsify the null hypothesis of uniformity at γ standard deviations is greater than or equal to that of the input). Note: to prove `β ≥ α` or something acceptable alike `lim(α-β, len(bitstream)) ➔ 0` for `len ➔ +∞`, it is not neccesary to determine, by α given, β in absolute terms (aka solving the NIST nightmare about stochastic entropy as an antagonist unpredictable unknwon barrier) but to find an acceptable relationship between the two.

NIST SP 800-90B requires an entropy estimate for non-vetted conditioning components. While the eventually-proved hypothesis, above presented, addresses a different, but valuable, problem. In fact, providing in input a true stochastic random source output (alike a quantum white-noise TRNG by very specific hardware) for which the α-ratio could be assumed as unity by construction (metric reference, unit of chaos), then every every same-length bit-stream can be compared with it to find the β-ratio within the related γ-sigmas confidence. Obviously, the short-finite length limits the confidence (or vice-versa explands the observing time) but how quickly statistical confidence converges matters a lot, in practical terms.

Even supposing that an `α=1` unit of stochastic white noise can exist by mathematical proof, and a ranking procedure, like the one presented above, allows to rate various sources in absolute terms ─ the NIST main quest about the adversarial min-entropy quantification remains a pure speculative matter for which, in practice, those RNG that systematically fail the STS are discarded (by falsifiability) and the others, including those marginally and locally doesn't match all the thresholds are still eligible (in fact, a quirk in 2GB can disappear in 4GB instead of worsening).

Or, as an *once-a-time* certification, a scientific imposture based on the faith that `α=1` RNG exists as real-world invariant-entity and on the trust that the *already-seen" past qualify it in such a manner the *yet-to-see* future can be given as granted. The latter isn't just optimistic, it is admitting that we cannot conceive an otherwise reality (or way of doing, aka business as usual). In fact, assuming "*continuity*" is reasonable, unless proven otherwise, within a certain confidence degree (aka the black swan, Taleb). While requiring it, as some people are intending certifications, is a dogmatic posture which is incompatible with the scientific-rooted nature of the NIST.

### Why not ChaCha20?

Linux cryptographic secure pseudorandom generator (CSPRNG) is based on the ChaCha20 algorithm. So, why not use it, and implement a multi-tables whitening hash inspired Murmur3, instead? First of all, ChaCha20 would have masquerade the uChaos failures (that required to be exposed, instead). Secondly, it would masquerade the uChaos achievements by its solid reputation. Third, because ChaCha20 is a red-flag in terms of code scanning and executing patterns. Let me clarify this specific point.

- The relevant aspects of *using vs not-using* ChaCha20 are emerging, after the development and passing tests, when integrating the uChaos functions with a ChaCha20 based PRNG engine: [x4cha8t.c](https://github.com/robang74/uchaosys/blob/1d0d38add72be7029f488bdaf4c98ba9646c16e1/kdev/x4cha8t.c), `2026-12-13`. It is not just a theoretical experiment but a library-prone way to approach some non-obvious threading models about "who trusts who, and for what" when random numbers (and thus cryptography) enter in the scene (aka a private userland TRNG).

The goal of uChaos tiny TRNGs is not to defend against a 0-ring or root-like antagonist on the local machine, but to maintain sovereignty and application independence over a fast, high-quality randomness availability, whilst reducing the static and dynamic recognisability of the engine and increasing the practical cost of selective observation or interception.

However, in this specific case the use of ChaCha20 induces a specifically recognisable executioning pattern that can be isolated and attacked, potentially in real-time (before the execution terminates or identifies the application). While some others uChaos TRNGs that adopt the MTBL approach are able to mutate in code execution and encoded data structures without losing performance and by a quick re-compilation (when written in a language that requires such pre-processing).

<br>

### μChaos minimal Linux qemu bootable system

This project is based on the previous case study `random.txt` in [WIP](https://github.com/robang74/working-in-progress?tab=readme-ov-file#working-in-progress), starting on **2026-01-26**. Which leveraged the [BMLS](https://github.com/robang74/bare-minimal-linux-system) testing system for evolving from shell script (PoC) to the kernel (MVP). The main goal of respawning from scratch the project on a new repository is to strip the project from all that stuff accumulated over and over during the experimental development.

* [Technical Presentation for Commercial Sponsorship](docs/uchaos-sponsorship-presentation.md) &nbsp;(2026-03-16)
* [Why it works so well as training consultancy content](docs/gemini-thinking-uchaosys-peer-review.md#why-it-works-so-well-as-training-consultancy-content) &nbsp;(2026-04-07)
* [uChaos from the mimal VM to a large fleet scale](docs/uchaos-from-the-mimal-vm-to-large-fleet-scale.md) &nbsp;(2027-11-03)

Last but not least, this project provides a micro Linux embedded system with a **footprint below 2MB** (including the kernel and the initramfs, cfr. [Components](README.md#components)) as the result of a building process starting from the sources. In fact, `/dev/uchaos` also passed the PractRand 256GB test.

![screenshot](docs/uchaosys-musl-linux-256GB-passed.png)

The screenshot above is about uChaoSys [v0.74](https://github.com/robang74/uchaosys/tree/v074), updated to musl 1.2.6 and linux 5.15.210, which despite the `initramfs.cpio.gz` containing the static-linked PractRand `RNG_test` file is 3 times larger than default and the RAM given to qemu is 1GB instead of 32MB, boots in less than 0.1s (0.098s).

- In **v0.75** also the boot time is improved down to 60ms (crf. [here](docs/uchaos-qemu-kvm-boot-screen.txt)).

Checking the information below and those reported in the link above, we can agree that this project is interesting from several point of views. Including the ability of self-hosting and self-executing in a cascade KVM 64MB to TCG 32MB, for example.

<br>

### Rationale

In this specific system configuration kernel is compiled in such a way that uChaos is the only source of entropy available (and just for seed the internal CRNG once) by loading the module which needs to [hack the kernel internals](docs/linux-kernel-internals-hacking.md) because backport fix from 6.x left a corner case uncovered.

It is worth to underline that this choice is not suggested as per a standard case use of uChaos but it is necessary for testing uChaos/CRNG duo excluding every possible internal source of interference: if it doesn't fail, it isn't because other sources of entropy are supplying.

- [A Paradigm Shift: from Entropy Collection to Chaos Conduction](docs/uchaos-the-entropy-paradigm-shift.md) &nbsp;(2026-03-19)
- [A Paradigm Shift: are ramdomness and certifications secure?](docs/linux-kernel-internals-hacking.md#randomness-and-security) &nbsp;(2026-05-06)

It is essential to underline that uChaos at the time of this text first writing (v0.6) was a 7½-weeks long project developed by a single person (started on 2026-01-26) while the randomness in kernel space is a decades long team collaboration project. Hence, the same results in the same conditions, whatever confirmed, isn't something trivial to achieve.

Last but not least, the chaos engine is **exactly** the same in kernel and user spaces: the same [`uchaos_dev.h`](kdev/uchaos_dev.h) translated in userspace by trivial macros. It compiles twice, and the two binaries never misalign: same file, same code. Audited once, it runs everywhere.

Check [this document](kdev/umkaos32.md) about `umkaos` 32bit i386 musl-static elf to learn about all the advantages offered by this approach and to download a pre-built executable that can be tested and integrated with a simple `popen()` to provide a 400MB/s RNG for the sake of every unprivileged userland application that wants to run unobserved: plausible deniability also at microcode level.

<br>

### Configuration

In this peculiar system configuration uChaos replaces all the entropy sources within the Linux kernel and creates a character device driver that can be seen as a side channel and/or a malicious entropy injection channel, as well.

Moreover, using extreme qemu parameters settings, it is possible testing the system into a condition of complete isolation (AFAIK) which grants the predictability by repeatability across reboots of the uchaos and Linux CRNG randomness providers, both.

<br>

### Quick Start

- Reference building OS: Ubuntu 22.04 LTS
- Update OS range: since 1st commit to the last one

> [!WARNING]
>
> Due to the recent and unusual network failures of the open source mirrors placed across the ocean, `make sources` might need to be executed a few times before complete correctly and in full. Tarball repositories aren't related with this project or github, but run by 3rd parties. Edit `cnfg/Makefile.musl` or `musl/Makefile` and choose your geographically nearest mirrors for the best download performances.

```sh
url="github.com/robang74/uchaosys.git"
git clone https://$url --jobs $(nproc)
cd uchaosys
#    git switch ${branch:-main}
#    make copysrc FROM=$prevpath
time make sources
#    real	 4m38.324s  <-- by a LTE 4G connection
time make buildall status
#    real	25m01.450s  <-- everything since v0.6.9

# to run uChaoSys on u/qemu
make runqemu
# to test self-hosting u/qemu
make qemutest

# function for generation rate test
px() { echo "px n:$1" >&2; eval parallel -uj$1 "'$2'" ::: {1..$1}; }
# to test speed and DRAM tail slayer jittering
px 8 "kdev/uckaos 16384"  | dd bs=1M of=/dev/null
#> Init mts 4096B access x7 times: 56 < 615.3 > 2966 nS
#> Init mts 4096B access x7 times: 51 < 558.6 > 2728 nS
#> Init mts 4096B access x7 times: 55 < 631.6 > 3083 nS
#> Init mts 4096B access x7 times: 83 < 878.6 > 4183 nS
#> Init mts 4096B access x7 times: 92 < 953.1 > 4513 nS
#> Init mts 4096B access x7 times: 102 < 1016.4 > 4614 nS
#> Init mts 4096B access x7 times: 93 < 930.1 > 4382 nS
#> Init mts 4096B access x7 times: 81 < 882.9 > 4241 nS
#> 1073741824 bytes (1.1 GB, 1.0 GiB) copied, 13.4836 s, 79.6 MB/s
px 4 "kdev/uckaos 32768"  | dd bs=1M of=/dev/null
#> 1073741824 bytes (1.1 GB, 1.0 GiB) copied, 11.6083 s, 92.5 MB/s
px 1 "kdev/uckaos 131072" | dd bs=1M of=/dev/null
#> 1073741824 bytes (1.1 GB, 1.0 GiB) copied, 43.1761 s, 24.9 MB/s

# QA w/ RNG_test using PractRand version 0.96
p8 | prnd/RNG_test stdin64
#> ...
#> rng=RNG_stdin64, seed=unknown
#> length= 1 gigabyte (2^30 bytes), time= 14.6 seconds
#>  no anomalies in 227 test result(s)
```

The instructions above are able to provide the same output in about 20m, depending on the download transfer rate, unfortunately these days many GNU repositories are experiencing severe downtime.

- [uchaosys snapshot](https://github.com/robang74/working-in-progress/tree/main/uchaosys.qemu) &nbsp; bzImage **v0.6.3** + uqemu **v0.6.6** + initramfs &hairsp;w/ uchaos **v0.7.0**

Considering that the system footprint is below 2MB, offering a binary sample makes sense independently from the outages. This snapshot is not supposed to be updated often, therefore refers to the above project link.

<br>

### Information

The data reported below are indicative and specific for every version. Since the tagged [v0.6.5](https://github.com/robang74/uchaosys/releases/tag/v0.6.5), this projects adopts the all-static policy (footprints: +3% sys, +1% musl) and boots on an experimental *frankenstein* glibc-musl all-static qemu compiled on Ubuntu 22.04 (footprint: +25% dev/build).

Reference processor **i5-8365**, toolchain metrics:

- `system building total time:  970 s  (16m 10s)`&hairsp;¹
- `dev/build environment size: 5480 MB (5.35 GB)`
- `repository .zip copy  size:  712 KB (pdf+img)`

Reference architecture **x86_64**, system footprint:

- `uncompressed .cpio    size:  672 KB`
- `initramfs.cpio.gz     size:  440 KB`
- `linux kernel image    size: 1472 KB`
- `qemu bootable system  size: 1912 KB (1.87 MB)`&hairsp;²

Running this minimal system, the essential metrics:

- `CPU single-pipeline KVM: sh start.sh -q -m 32`
- `total time for being ready to user: 0.056 s `**!!!**
- `total available memory in userland: 18752 KB`
    - `host: 32768, zram: -4688, cpio:  -672 KB`
    - `mlnx: 23528, used: -2400, buff: -1556 KB`

It is interesting to note how the memory is allocated&hairsp;.<br>

¹ in v0.6.8 without sources download variable time.<br>
² without `RNG_test` for which .cpio size +2.28 MB.

**TODO**: replacing the initramfs with an EROFS root filesystem.

<br>

### Components

- **musl v1.2.15**, and related packages for the cross-compilation toolchain;
- **busybox v1.38**, as the whole initramfs system component and user shell;
- **linux v5.15.202**, as the kernel from a very widely spread LTS branch;
- **uchaosbox & dev.ko**, as userland utility toolbox and char device driver;
- **qemu v10.2.2**, as machine emulator with virtio/microvm/q35 support.

#### External tools

- [dL1](https://github.com/robang74/bare-minimal-linux-system/raw/refs/heads/main/update/common/usr/bin/RNG_test.gz.sh) &dash; **PractRand RNG_test**, external static tool for testing randonmess quality
- [dL2](https://raw.githubusercontent.com/robang74/gzcmd.sh/refs/heads/main/gzcmd.sh) &dash; **gzcmd.sh**, converts an executable in a gziped self-extracting executable
- [dL3](https://github.com/robang74/working-in-progress/raw/refs/heads/main/uchaosys.qemu/upexec) &dash; **upexec**, executes an ELF by stdin, usage: `zcat elf.gz | upexec [args]`

While PractRand `RNG_test` (2288&nbsp;KB) is indispensable for testing, the `gzcmd.sh` is also relevant despite initramfs compression. In fact, the unreclaimable memory is allocated to host the uncompressed initramfs (aka `cpio` archive).

The `RNG_test.gz.sh` (906&nbsp;KB) is 1366&nbsp;KB lighter than the original, as much as the `bzImage`. Indeed, `RNG_test` requires a lot of RAM when working versus which the gzcmd saving isn't relevant but the rationale remains, presented here as a practical example.

However, using gzcmd executables make sense only when a storage is available. Otherwise there are two copies in RAM, at least. After all, `gzcmd.sh` exists as an alternative to compressed archives and initramfs is nothing else than a compressed `cpio` archive.

<br>

### Hacked μ-qemu

- [μ-footprint hacked qemu edition](qemu/) &hairsp;host page, last version

Since v0.6.5 this project also provides the option of compiling an experimental *frankenstein* [glibc-musl static](qemu/glibc-musl-fix.c) edition of the `qemu-system-x86_64` binary ([v0.7.2](https://github.com/robang74/uchaosys/releases/tag/v0.7.2): 7260&nbsp;KB, -3% minz w/lto) which uses a subset of ROMs (360&nbsp;KB, tgz: 219&nbsp;KB).

> FILE: 'qemu-system-x86_64.gz.sh', HEAD: 982 (1024),
> GZIP: 2651108 (2589 Kb, 35 %), GZSH: v0.1.8

> FILE: 'RNG_test.gz.sh', HEAD: 972 (1024),
> GZIP: 921418 (900 Kb, 39 %), GZSH: v0.1.8

It is worth to note that the whole package uChaoSys + u-QEMU + RNG_test once compressed – by [`gzcmd.sh`](https://github.com/robang74/bare-minimal-linux-system/blob/main/gzcmd.sh) in a self-executable or by `gzip` into the `initramfs.cpio.gz` – remains **under 6MB** (precisely 5.99&nbsp;MB).

The result above has been achieved in 7-days from the initial commit of this project. Here below after 1mo:

![from-pre-kernel-boot-time-to-console.png](docs/from-pre-kernel-boot-time-to-console.png)

Pre-Kernel boot time related to qemu, KVM and bios/roms is:
- `0.251 / 1.896 = 0.13 s` **→** total: `0.298 s` (verbose printouts on the console)
- `0.219 / 1.896 = 0.12 s` **→** total: `0.208 s` (**quiet**, boot data collection by dmesg)

Printouts on the console are responsible for not less than 1/3 of the boot time **!!!**

```sh
virt/qemu-system-x86_64 -m 32 -kernel bzImage -initrd initramfs.cpio.gz \
-nographic -vga none -display none -no-reboot -name tinylnx -enable-kvm \
-cpu host,migratable=off,+invtsc -overcommit mem-lock=on -append 'quiet '\
'HOST=x86_64 root=/dev/ram0 init=/init console=ttyS0,115200n8 net.ifnames=0 '\
'nokaslr' -M q35,accel=kvm,usb=off,vmport=off,dump-guest-core=off -boot order=dc
```

<br>

### Building system

The current build is based on `musl-cross-make` and it isn’t for the faint-hearted, precisely because you have to manually manage dependencies, cross-compilation patches, unpacking tarballs and merging filesystems. This introduces significant overhead in development, but this approach is also the only way to be aware of what goes into it, why and how.

Instead, more advanced tools like Yocto make choices (reasonable and even better or more stable/tested) and they hide those choices or conceal the details, which in certain contexts are by no means negligible. They are negligible for the users, but not for the author who chooses to think outside the box and therefore have a pressing need to know details.

Hence, the first step to take immediately after the exploration phase, would be adopting `Buildroot` which is a `Makefile` creator, which is considerably more transparent than Yocto. At that point, the Buildroot output would be Makefile-comparable with the previous hand-made version. The transition will be easier once having started with `musl-cross-make` and the relevant details have been clarified.

<br>

### License

The overall license for the uChaoSys binaries is dependent on the system components thus the GPLv2 is the reference as the most demanding license among those involved as long as "GPLv2 or later" means GPLv2 as an option.

Differently from code, documentation is under a different license entirely, usually CC BY-NC-ND 4.0 because code is about implementation of something that documentation presents. Therefore, the two serve two different, even if complementary, purposes.
