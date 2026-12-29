#
# (c) 2026, Roberto A. Foglietta <roberto.foglietta@gmail.com>, MIT license
#     Makefile created by converting the initial make.lst shell script
#

# Settings /////////////////////////////////////////////////////////////////////
ARCH         ?= x86_64
ENV_VARS     ?=
NCPU         ?= $(shell nproc)
MUSLCFGMAK   := cnfg/musl-125x.config.mak
BBOXCFG      := $(shell ls -1 cnfg/busybox-*.config 2>/dev/null | tail -n1)
GZIP         := $(shell command -v zstd pigz gzip 2>/dev/null | head -n1)

# Extract kernel version from config
KERNVER      := $(shell cut -d\# -f1 $(MUSLCFGMAK) 2>/dev/null | grep "LINUX_VER = [0-9]" |\
                 tail -n1 | tr -dc 0-9.)
KVER_SHORT   := $(shell echo $(KERNVER) | tr -dc 0-9 | head -c3)x
KERNCFG      := cnfg/linux-$(KVER_SHORT).config

# Paths
VDIR         := virt
SDIR         := musl/sources
KDIR         := musl/linux-$(KERNVER)
QBIN         := qemu-system-$(ARCH)
QARM         := qemu-aarch64-static
MUSLTGZ      := musl-output.tar.gz
LNXPATH      := kdev/linux-kernel
CCPREFIX     := $(ARCH)-linux-musl-
CPIOTMP      := cpio.tmp
KMOD         := uchaos_dev.ko

OUTPUT       ?= musl/output
KIMG         := $(KDIR)/bzImage
HDIR         := $(CURDIR)/$(OUTPUT)/$(ARCH)-linux-musl/include
export PATH  := $(CURDIR)/$(OUTPUT)/bin:$(CURDIR)/$(OUTPUT)/$(ARCH)/bin:$(PATH)

# Tools and Options
HOSTCC       := gcc
CC           := $(CCPREFIX)gcc
CPP          := ${CCPREFIX}g++
LD           := ${CCPREFIX}ld
AR           := ${CCPREFIX}ar
NM           := ${CCPREFIX}nm
export  STRIP="${CROSS_COMPILE}strip"
EXTRA_CFLAGS += -falign-functions=32
OPTS         := ARCH=$(ARCH) CROSS_COMPILE=$(CCPREFIX)
OPTS         += CCPREFIX=$(CCPREFIX) KERNVER=$(KERNVER)
OPTS         += EXTRA_CFLAGS="$(EXTRA_CFLAGS)" PATH=$(PATH)

export EXTRA_CFLAGS := $(EXTRA_CFLAGS)

VIMG_RAMFS   := virt/initramfs.cpio.gz

KDIR_FILES   := $(addprefix $(KDIR)/, vmlinux bzImage System.map)
VIRT_FILES   := $(addprefix virt/, *.bin *.rom .done $(QBIN) initramfs.cpio.gz bzImage)
CONF_FILES   := $(addsuffix /.conf, bbox musl $(KDIR))
DONE_FILES   := $(addsuffix /.done, $(SDIR) $(OUTPUT) virt)

ARTIFACTS    := prnd/RNG_test zcmd/uzpack $(VIRT_FILES) qemu/output/ ucfg/pkg-config
ARTIFACTS    += $(KDIR_FILES) $(CONF_FILES) $(SDIR)/.done $(OUTPUT)/.done $(LNXPATH)
ARTIFACTS    += minz/.done kdev/uckaos kdev/umkaos kdev/$(KMOD)* qemu/$(QARM)
ARTIFACTS    += bbox/busybox.elf bbox/.config cpio.cpio $(CPIOTMP)/ usrl/uchaosbox

MAKELNX      := $(MAKE) $(OPTS)
MAKELOG      := make.log

TRGDONE      := ucfg/pkg-config $(MUSLTGZ) bbox/busybox.elf
TRGDONE      += kdev/$(KMOD) $(VIMG_RAMFS) $(KIMG) qemu/output/$(QBIN)
TRGDONE      += usrl/uchaosbox kdev/uckaos kdev/umkaos zcmd/uzpack prnd/RNG_test

define print_size
	du -$(2)s $(1) | sed -e "s/^/size: /" -e "s/\t/ $(3) /"
endef

define print_line
	echo "$2 $1 $(shell date +%s) $2 $@: $^" | tee -a $(MAKELOG)
endef

define print_start
	echo "$1"; $(call print_line,"START","=o="); echo "$2"
endef

define print_stop
	$(call print_line,"STOP ","~x~");
endef

define print_status
	for i in $(TRGDONE); do ok="done"; test -e "$$i" || ok="todo"; \
		echo "  $$i: $$ok"; done | grep -e ": $1$$"  || echo "  none"
endef

.PHONY: all update sources buildall install status _status default

all:
	rm -f $(MAKELOG)
	for tg in buildall status; do $(MAKELNX) $$tg || exit 1; done
	@$(call print_stop)

_status:
	@echo
	@echo "COMPLETED targets:"
	@$(call print_status,"done")
	@echo
	@echo "YETUNDONE targets:"
	@$(call print_status,"todo")
	@echo

status:
	@make _status | tee -a $(MAKELOG)

# target: sources //////////////////////////////////////////////////////////////
.PHONY: update defconfig sources _sources uzpack resync

MUSL_DPNDS := $(wildcard cnfg/Makefile.*)
MUSL_DPNDS += $(wildcard cnfg/hashes/*.sha1)
MUSL_DPNDS += $(MUSLCFGMAK)

PATCH_NAME := printk-early-boot-timestamps-hack-v6
PATCH_NAME += bothering-warn_unseeded_randomness-fix
PATHC_KDIR := musl/patches/linux-$(KERNVER)

.sync: | .gitmodules
	@$(call print_start,"","Wait updating project dependencies ...")
	git submodule update --init --recursive --depth 32 \
	  --single-branch --jobs $(NCPU)
	@echo
	touch $@

resync:
	@$(call print_start,"","")
	@rm -f .sync
	make .sync

musl/.conf: | .sync
	@$(call print_start,"","")
	mkdir -p musl/hashes $(PATHC_KDIR)
	cp -arLf cnfg/hashes/*.sha1 musl/hashes/
	cp -alLf cnfg/Makefile.musl musl/Makefile
	cp -alLf cnfg/Makefile.lite musl/litecross/Makefile
	for fp in $(PATCH_NAME); do \
	  cp -alLf cnfg/$$fp.patch $(PATHC_KDIR)/0001-$$fp.diff; done
	cp -alLf $(MUSLCFGMAK) musl/config.mak
	for i in pcre2 glib zlib; do grep -q "/$$i-" musl/.gitignore ||\
	  echo "/$$i-*/" >> musl/.gitignore; done
	touch $@

zcmd/uzpack: | .sync
	@$(call print_start,"","")
	make -C zcmd uzpack -j1

uzpack: | zcmd/uzpack

$(SDIR)/.done: cnfg/musl-gcc-cp-make-lang-in.patch | musl/.conf
	@$(call print_start,"","Wait downloading sources ...")
	make -C musl extract_all -j$(NCPU)
	patch -Rfp1 --dry-run < $^ >&- || patch -p1 < $^
	@$(call print_stop)
	@echo "Sources download completed successfully"
	@echo
	touch $@

update: | .sync
	@$(call print_stop)

define subrepo_update
	@echo "Updating $1 at the $2 branch HEAD"
	cd $3 && git fetch origin $2 --jobs $(NCPU) \
	  && git checkout FETCH_HEAD
endef

updatebbox: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,busybox,uchaosys,bbox)

updatezcmd: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,uzpexec,master,zcmd)

updateminz: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,miniz,uchaosys,minz)

updatemusl: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,musl,master,musl)

updateucfg: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,ucfg,master,ucfg)

updateprnd: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,pracrand,devel,prnd)

updateslrp: | .sync
	@$(call print_start,"","")
	@$(call subrepo_update,libslirp,v4.9.4,qemu/slirp)

.defcfg: | .sync
	@$(call print_start,"","")
	rm -f $(KDIR)/.hdrs $(SDIR)/.done
	rm -f bbox/.config bbox/.conf
	rm -f musl/.conf $(MAKELOG)
	cp -f cnfg/uchaos_tbl.h kdev
	make musl/.conf
	@touch $@

defconfig:
	rm -f .defcfg
	@$(call print_start,"","")
	make .defcfg
	@$(call print_stop)

_sources: | $(SDIR)/.done qemu/src/.done
	@$(call print_stop)

sources: .defcfg
	@$(call print_start,"","")
	@make _$@
	@$(call print_stop)

copysrc:
	@$(call print_start,"","")
	@test -d  $(FROM)/
	make update
	cp -arlLf $(FROM)/$(SDIR) musl/
	cp -arlLf $(FROM)/qemu/v*.tar.* qemu/
	rm -f $(SDIR)/.done
	make .defcfg
	@echo
	@$(call print_stop)
	du -ks qemu/v*.tar.* $(SDIR)
	@echo

# target: toolchain ////////////////////////////////////////////////////////////
.PHONY: toolchain _toolchain

ODIR := $(shell realpath $(OUTPUT))

install-toolchain:
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl install-toolchain DESTDIR=$(ODIR) -j$(NCPU)

$(OUTPUT)/.done: | $(SDIR)/.done
	@$(call print_start,"","")
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl toolchain -j$(NCPU)
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl install-toolchain DESTDIR=$(ODIR) -j$(NCPU)
	ln -sf ./ $(OUTPUT)/usr
	make      $(OUTPUT)/bin/pkg-config
	test -L   $(OUTPUT)/$(ARCH)-linux-musl || \
	  cp -arf $(OUTPUT)/$(ARCH)-linux-musl/* $(OUTPUT) ||:
	rm  -rf   $(OUTPUT)/$(ARCH)-linux-musl
	ln -sf ./ $(OUTPUT)/$(ARCH)-linux-musl
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl extra-libs EXTRALIBS=1 -j$(NCPU) \
	  EXTRA_CFLAGS="-isystem $(ODIR)/include" EXTRA_LDFLAGS="--sysroot=$(ODIR)"
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl install-libs DESTDIR=$(ODIR) -j$(NCPU)
	test -L   $(OUTPUT)/$(ARCH)-linux-musl || \
	  cp -arf $(OUTPUT)/$(ARCH)-linux-musl/* $(OUTPUT) ||:
	rm  -rf   $(OUTPUT)/$(ARCH)-linux-musl
	ln -sf ./ $(OUTPUT)/$(ARCH)-linux-musl
	@$(call print_stop)
	touch $@

$(MUSLTGZ): | $(OUTPUT)/.done
	@$(call print_start,"","")
	tar -c $(OUTPUT)/ | $(GZIP) -1c >$@
	@echo
	@$(call print_size,$(OUTPUT)/,m,MB)
	@$(call print_size,$@,m,MB)
	@echo

_toolchain: musl/.conf bbox/.config $(KDIR)/.config | $(MUSLTGZ)

toolchain:
	@$(call print_start,"","")
	make _$@
	@$(call print_stop)

# target: bzImage //////////////////////////////////////////////////////////////
.PHONY: bzImage _bzImage

$(KDIR)/.config: | $(MUSLTGZ)
	cp -alLf $(KERNCFG) $(KDIR)/.config ||:

$(KDIR)/.conf: | $(KDIR)/.config
	@$(call print_start,"","")
	$(MAKELNX) -C $(KDIR) olddefconfig -j$(NCPU)
	touch $@

IPATH := $(CURDIR)/$(OUTPUT)/$(ARCH)-linux-musl

$(KDIR)/.hdrs: | $(KDIR)/.conf
	@$(call print_start,"","")
	$(MAKELNX) -C $(KDIR) INSTALL_HDR_PATH=$(IPATH) headers_install -j$(NCPU)
	touch $@

KOBJDIR := $(KDIR)/tools/objtool/

$(KIMG): | $(KDIR)/.hdrs
	@$(call print_start,"","")
	gcc -c cnfg/zstd_stub.c -o $(KOBJDIR)/zstd_stub.o
	grep -q "zstd_stub.o" $(KOBJDIR)/Makefile ||\
	sed -e "s,\(LDFLAGS.*LIBELF_LIBS.\),\\1 zstd_stub.o," -i $(KOBJDIR)/Makefile
	$(MAKELNX) HOSTCC=$(HOSTCC) -C $(KDIR) all EXTRALIBS=1 -j$(NCPU) \
	  EXTRA_CFLAGS="-isystem $(ODIR)/include" EXTRA_LDFLAGS="--sysroot=$(ODIR)"
	@$(call print_stop)
	cp -alLf $(KDIR)/arch/$(ARCH)/boot/bzImage $@
	@echo
	@strings $(KDIR)/vmlinux | grep -e "^Linux version" | tr , \\n
	@$(call print_size,$@,k,KB)
	@echo
	touch $@

_bzImage: $(KIMG)

bzImage:
	@$(call print_start,"","")
	make _$@
	@$(call print_stop)

# target: busybox //////////////////////////////////////////////////////////////
.PHONY: busybox _busybox

bbox/.config: | $(MUSLTGZ)
	@$(call print_start,"","")
	cp -alLf $(BBOXCFG) bbox/.config ||:

bbox/.conf: | bbox/.config
	@$(call print_start,"","")
	yes "" |  $(MAKE) $(OPTS) -j1 -C bbox oldconfig
	@$(call print_stop)
	touch $@

bbox/busybox.elf: | bbox/.conf
	@$(call print_start,"","")
	rm -f $@
	$(MAKELNX) -C bbox busybox -j$(NCPU)
	@$(call print_stop)
	cp -alLf bbox/busybox $@
	@echo
	@file $@ | cut -d, -f1,2,4; $(call print_size,$@,k,KB)
	@echo

_busybox: | bbox/busybox.elf

busybox:
	@$(call print_start,"","")
	make _$@
	@$(call print_stop)

# target: miniz ////////////////////////////////////////////////////////////////
.PHONY: miniz

minz/.done: | .sync
	@$(call print_start,"","")
	cd minz && $(OPTS) SKIPTESTS=1 sh amalgamate.sh
	@$(call print_stop)
	touch $@

miniz: minz/.done

# target: uchaos ///////////////////////////////////////////////////////////////
.PHONY: uchaos

$(LNXPATH): | $(KDIR)
	@$(call print_start,"","")
	ln -sf ../$(KDIR) $@

$(KDIR)/System.map: $(KIMG)

kdev/$(KMOD): $(KDIR)/System.map | $(LNXPATH) $(MUSLTGZ)
	@$(call print_start,"","")
	CC="$(CC) -static -mavx2 -O2" $(MAKELNX) -C kdev dist
	@$(call print_stop)
	@echo
	touch $@

usrl/uchaosbox: | $(MUSLTGZ) minz/.done
	@$(call print_start,"","")
	$(MAKELNX) -C usrl uchaosbox -j$(NCPU)
	@$(call print_stop)
	@echo

uchaos: | $(LNXPATH) kdev/$(KMOD) usrl/uchaosbox
	@$(call print_start,"","")
	@file kdev/$(KMOD) | cut -d, -f1,6-
	@file kdev/$(KMOD) | cut -d, -f2-4
	@strings kdev/$(KMOD) | grep -e "^version=" | tr '\n' ' '
	@$(call print_size,kdev/$(KMOD),b,bytes)
	@echo

# target: rngtest //////////////////////////////////////////////////////////////
.PHONY: rngtest

prnd/RNG_test: | $(MUSLTGZ)
	@$(call print_start,"","")
	[ ! -e $@.wasm ] || $(MAKE) -C prnd distclean
	$(MAKELNX) CCSYSROOT="-static -mavx2" -C prnd RNG_test -j$(NCPU)
	@$(call print_stop)

rngtest: prnd/RNG_test
	@$(call print_start,"","")
	@file $< | cut -d, -f1,2,4; $(call print_size,$<,k,KB)
	@echo

# target: install //////////////////////////////////////////////////////////////
.PHONY: install glib

$(CPIOTMP)/.done: | bbox/busybox.elf kdev/$(KMOD) usrl/uchaosbox zcmd/uzpack
	@$(call print_start,"","")
	mkdir -p $(CPIOTMP)/
	cp -arf cpio/* $(CPIOTMP)/
	cd $(CPIOTMP) && mkdir -p tmp/ var/log/ lib/modules/ usr/bin/
	cp -alLf kdev/$(KMOD) $(CPIOTMP)/lib/modules/$(KMOD)
	cp -alLf bbox/busybox.elf $(CPIOTMP)/usr/bin/busybox
	cp -alLf usrl/uchaosbox kdev/u?kaos $(CPIOTMP)/usr/bin/
	cp -alLf zcmd/uzpexec zcmd/uzpack $(CPIOTMP)/usr/bin/
	chmod +x $(CPIOTMP)/init
	# Symbolic links
	ln -sf bin $(CPIOTMP)/usr/sbin
	ln -sf bin/busybox $(CPIOTMP)/linuxrc
	ln -sf usr/sbin $(CPIOTMP)/sbin
	ln -sf usr/bin $(CPIOTMP)/bin
	ln -sf busybox $(CPIOTMP)/bin/sh
	touch $@

$(VIMG_RAMFS): | $(CPIOTMP)/.done
	@$(call print_start,"","")
	mkdir -p $(VDIR) &&	cd $(VDIR) && sh start.sh -U
	@$(call print_size,$@,k,KB)
	@$(call print_stop)

$(VDIR)/$(KIMG): | $(KIMG)
	cp -alLf $(KIMG) $(VDIR)/

$(VDIR)/$(QBIN): | qemu/output/$(QBIN)
	cp -alf qemu/output/* $(VDIR)/

$(VDIR)/.done: | $(VDIR)/$(KIMG) $(VDIR)/$(QBIN) $(VIMG_RAMFS)
	touch $@

$(OUTPUT)/lib/libglib-2.0.a:
	@$(call print_start,"","")
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl glib DESTDIR=$(ODIR) -j$(NCPU)
	# EXTRA_CFLAGS="-isystem $(ODIR)/include" EXTRA_LDFLAGS="--sysroot=$(ODIR)"
	test -L   $(OUTPUT)/lib/$(ARCH)-linux-gnu || \
	  cp -arf $(OUTPUT)/lib/$(ARCH)-linux-gnu/* $(OUTPUT)/lib ||:
	rm  -rf   $(OUTPUT)/lib/$(ARCH)-linux-gnu
	ln -sf ./ $(OUTPUT)/lib/$(ARCH)-linux-gnu

glib: $(OUTPUT)/lib/libglib-2.0.a

# //////////////////////////////////////////////////////////////////////////////
.PHONY: clean realclean veryclean deepclean distclean

clean:
	@$(call print_start,"","Removing artifacts and cleaning virt/ folder")
	rm -rf $(ARTIFACTS) $(SDIR)/*.tmp minz/amalgamation
	rm -f $(shell ls -1d virt/* 2>/dev/null | grep -v start.sh ||:)
	@echo "Removing custom configuration files and links"
	rm -f .defcfg
# Protected by: test -r musl/config.mak
	rm -f musl/{config.mak,.conf}
# Protected by: test -r $lnxpath/.config
	rm -f $(KDIR)/{.config,.conf,.hdrs}
# Protected by: test -r bbox/.config
	rm -f bbox/.config
# Remove all the hashes added, as well
	rm -f musl/$(shell cd cnfg && command ls -1 hashes/* 2>/dev/null ||:)
# Remove qemu binary
	rm -f qemu/$(QBIN) qemu/output/$(QBIN)
	@$(call print_stop)

veryclean: clean
	@$(call print_start,"","Cleaning ...")
	rm -rf minz/_build/ qemu/src/
	for dir in kdev usrl prnd; do make -C $$dir $@ ||:; done
# Call zig veryclean
	make -C zig $@
# Call zcmd clean
	make -C zcmd clean
# Call qemu/make.sh clean
	cd qemu && sh make.sh $@
# Call prnd/make veryclean
	for dir in bbox qemu; do make -C $$dir clean ||:; done
	$(MAKELNX) -C musl clean || make -C musl clean
	@$(call print_stop)

deepclean: veryclean
	@$(call print_start,"","Removing everything apart from the updated repo")
	cd qemu && sh make.sh $@
	make -C bbox clean
	$(MAKELNX) -C musl $@ || make -C musl $@
	rm -rf $(MUSLTGZ) $(LNXPATH) $(MAKELOG) .sync
	@$(call print_stop)

distclean: deepclean
	@$(call print_start,"","Removing everything")
	cd qemu && sh make.sh $@
	make -C zcmd $@
	make -C zig $@
	rm -rf $(SDIR)
	@$(call print_stop)

# target: build related ////////////////////////////////////////////////////////
.PHONY: buildemu _buildemu buildsys qemu-arm64 pkg-config qemu
.PHONY: qemu_todo qemu_todo_1 qemu_todo_2 qemu_todo_3 qemu_todo_4

ucfg/pkg-config: | .sync
	@$(call print_start,"","")
	cd ucfg && $(HOSTCC) $(EXTRA_CFLAGS) -o pkg-config main_posix.c -s -O1

$(OUTPUT)/bin/pkg-config: | ucfg/pkg-config
	mkdir -p $(shell dirname $@)
	cp -arlf ucfg/pkg-config $@ # RAF,TODO: using install is better

pkgconfig: | $(OUTPUT)/bin/pkg-config

qemu/$(QARM): | qemu/output/$(QBIN)
	@$(call print_start,"","")
	cd qemu && sh aarm64.txt
	@$(call print_stop)

qemu-arm64: qemu/$(QARM)

qemu/src/.done: | .sync
	@$(call print_start,"","")
	cd qemu && sh make.sh sources
	@$(call print_stop)
	touch $@

qemu_todo_1: | $(OUTPUT)/.done

qemu_todo_2: | minz/.done

qemu_todo_3: | ucfg/pkg-config

qemu_todo_4: | qemu/src/.done

qemu_todo_5: | $(OUTPUT)/lib/libglib-2.0.a

#
# 3: $(OUTPUT)/bin/pkg-config
#
# RAF: the n.3 is skipped because adding 'pkg-config' into the 'output'
# compiling environment creates a condition for which it search within
# that space but glib isn't installed there, despite being present.
# It is present but not copied or related with the host system one.
#
# Once installed, the pkg-config requires the correct path settings for
# finding it. Apart from the need to build it, before being installed.
# For this reason, the quick workaround is skipping to install pkg-config
# and let the custom qemu 'make.sh' script pass to the linker as static.
#
# The correct approach isn't to have a glib-Frankenstein binary but one
# that links dynamically against 'glib' but this would break portability
# and in some minor extent the PractRand/NIST tests withing micro-qemu.
#
qemu_todo:
	for i in 1 2 3 4 5; do $(MAKELNX) qemu_todo_$$i; done

_qemu: qemu_todo | zcmd/uzpack
	@$(call print_start,"","")
	cd qemu && rm -f output/$(QBIN) && sh make.sh
	sh zcmd/uzpack.sh -9 qemu/output/$(QBIN) $(QBIN).uzp
	mv -f $(QBIN).uzp qemu/output/$(QBIN)
	touch $@
	@$(call print_stop)

qemu/output/$(QBIN):
	make _qemu

qemu:
	@$(call print_start,"","")
	make _$@
	@$(call print_stop)

_toolchain: musl/.conf bbox/.config $(KDIR)/.config | $(MUSLTGZ)

buildsys: _toolchain
	@$(call print_start,"","")
	for tg in _bzImage _busybox minz/.done kdev/$(KMOD) rngtest uchaos; do \
	  $(MAKELNX) $$tg || exit 1; done
	@$(call print_stop)

_buildemu: qemu/output/$(QBIN)
	@$(call print_stop)

buildemu: buildsys
	@$(call print_start,"","")
	make _$@
	@$(call print_stop)

buildall: buildsys
	@$(call print_start,"","")
	make _buildemu
	@$(call print_stop)

# targets: qemu related ////////////////////////////////////////////////////////
.PHONY: qemutest qemurset runqemu

qemurset:
	@$(call print_start,"","")
	rm -rf $(CPIOTMP)/virt $(CPIOTMP)/.done $(VDIR)/.done $(VIMG_RAMFS)
	$(MAKELNX) $(VDIR)/.done

qemutest: | $(VDIR)/.done
	@$(call print_start,"","Prepare and start a self-hosting KVM")
	rm -rf $(CPIOTMP)/virt
	sh cpio.sh -c
	cp -arf virt/ $(CPIOTMP)
	cd virt && $(ENV_VARS) KARGS="UCTEST=9" sh start.sh -uqm64 -M q35

runqemu: | $(VDIR)/.done
	@$(call print_start,"","Prepare and start the KVM 64MB machine")
	cd virt && $(ENV_VARS) sh start.sh -qm64 -M q35

# targets: userland TNGs ///////////////////////////////////////////////////////

urng:
	@$(MAKELNX) -C kdev $@ -j$(NCPU)

urngclean:
	@$(MAKELNX) -C kdev $@

