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
EXTRA_CFLAGS += -falign-functions=32
export EXTRA_CFLAGS := $(EXTRA_CFLAGS)
OPTS         := ARCH=$(ARCH) CROSS_COMPILE=$(CCPREFIX)
OPTS         += CCPREFIX=$(CCPREFIX) KERNVER=$(KERNVER)
OPTS         += EXTRA_CFLAGS="$(EXTRA_CFLAGS)" PATH=$(PATH)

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
TRGDONE      += kdev/$(KMOD) virt/initramfs.cpio.gz $(KIMG) qemu/output/$(QBIN)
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
	touch $@

zcmd/uzpack: | .sync
	@$(call print_start,"","")
	make -C zcmd uzpack -j1

uzpack: | zcmd/uzpack

$(SDIR)/.done: cnfg/musl-gcc-cp-make-lang-in.patch | musl/.conf
	@$(call print_start,"","Wait downloading sources ...")
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl extract_all -j$(NCPU)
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
	@$(MAKELNX) .defcfg
	@$(call print_stop)

_sources: | $(SDIR)/.done qemu/src/.done
	@$(call print_stop)

sources: .defcfg
	@$(call print_start,"","")
	@$(MAKELNX) _$@
	@$(call print_stop)

copysrc:
	@$(call print_start,"","")
	@test -d  $(FROM)/
	$(MAKELNX) update
	cp -arlLf $(FROM)/$(SDIR) musl/
	cp -arlLf $(FROM)/qemu/v*.tar.* qemu/
	rm -f $(SDIR)/.done
	$(MAKELNX) .defcfg
	@echo
	@$(call print_stop)
	du -ks qemu/v*.tar.* $(SDIR)
	@echo

# target: toolchain ////////////////////////////////////////////////////////////
.PHONY: toolchain storage restore freeze defrost _toolchain

X86_DIR := $(ARCH)-linux-musl
BLD_DIR := musl/build/local/$(X86_DIR)
INCLUDS := gcc/gcc musl/obj sysroot

$(OUTPUT)/.done: | $(SDIR)/.done
	@$(call print_start,"","")
	make $(OUTPUT)/bin/pkg-config
	#$(MAKELNX) HOSTCC=$(HOSTCC) TOPDIR=$(CURDIR)/musl -C musl install -j$(NCPU)
	$(MAKELNX) HOSTCC=$(HOSTCC) MSLDIR=$(CURDIR)/musl -C musl -j$(NCPU) all
	$(MAKELNX) HOSTCC=$(HOSTCC) MSLDIR=$(CURDIR)/musl -C musl -j$(NCPU) install
	# RAF,TODO: this might be resolved by DEST= install
	# cd $(OUTPUT) && test -L $(X86_DIR) \
	# || { tar -C $(X86_DIR) -c . | tar -x \
	#   && rm -rf $(X86_DIR) && ln -sf . $(X86_DIR); }
	# for d in $(INCLUDS); do cp -arf $(BLD_DIR)/obj_$$d/include $(OUTPUT); done
	@$(call print_stop)
	touch $@

$(MUSLTGZ): $(OUTPUT)/.done
	@test -e $@ || make storage

toolchain: musl/.conf bbox/.config $(KDIR)/.config
	@$(call print_start,"","")
	$(MAKELNX) $(MUSLTGZ) -j$(NCPU)
	@$(call print_stop)

storage:
	@$(call print_start,"","")
	tar -c $(OUTPUT)/ | $(GZIP) -1c >$(MUSLTGZ)
	@$(call print_stop)
	@$(call print_size,$(OUTPUT)/,m,MB)
	@$(call print_size,$(MUSLTGZ),m,MB)
	@echo

restore:
	@$(call print_start,"","Wait for $(MUSLTGZ) restoring...")
	$(GZIP) -dc $(MUSLTGZ) | tar -x
	@$(call print_stop)

FLE2FZ := $(CONF_FILES) $(DONE_FILES) .sync
FROZEN := musl-build.tar.gz
FRZDIR := musl/build

defrost:
	test -e $(FROZEN)
	@$(call print_start,"","Wait for $(FROZEN) restoring...")
	rm -rf $(FRZDIR) & rm -rf $(OUTPUT); wait
	$(GZIP) -dc $(FROZEN) | tar -x & make restore; wait
	#touch .sync $(CONF_FILES) $(DONE_FILES)
	#rm -f $(OUTPUT)/.done; make defconfig toolchain
	#$(MAKELNX) HOSTCC=$(HOSTCC) TOPDIR=$(CURDIR)/musl $(OUTPUT)/.done -j$(NCPU)
	@$(call print_stop)

freeze:
	@$(call print_start,"","")
	tar -c $(FRZDIR) $(shell ls -1 $(FLE2FZ) 2>&-) | $(GZIP) -1c >$(FROZEN)
	@$(call print_stop)
	@$(call print_size,$(FRZDIR)/,m,MB)
	@$(call print_size,$(FROZEN),m,MB)
	@echo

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

$(KIMG): | $(KDIR)/.hdrs
	@$(call print_start,"","")
	ln -sf /usr/lib/x86_64-linux-gnu/libzstd.so* $(OUTPUT)/lib # RAF, TODO
	$(MAKELNX) -C $(KDIR) all -j$(NCPU)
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
	@$(MAKELNX) _bzImage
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

#
# RAF,TODO: includes the extra flags into makelnx
#
bbox/busybox.elf: | bbox/.conf
	@$(call print_start,"","")
	rm -f $@
	$(MAKELNX) -C bbox busybox -j$(NCPU) \
	EXTRA_LDFLAGS="--sysroot=$(CURDIR)/$(OUTPUT)" \
	EXTRA_CFLAGS="-falign-functions=32 -isystem $(CURDIR)/$(OUTPUT)/include"
	@$(call print_stop)
	cp -alLf bbox/busybox $@
	@echo
	@file $@ | cut -d, -f1,2,4; $(call print_size,$@,k,KB)
	@echo

_busybox: | bbox/busybox.elf

busybox:
	@$(call print_start,"","")
	make _busybox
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

#
# RAF,TODO: change all the -mavx2 in -march x86 v3
#
kdev/$(KMOD): $(KDIR)/System.map | $(LNXPATH) $(MUSLTGZ)
	@$(call print_start,"","")
	$(MAKELNX) -C kdev dist -j$(NCPU) \
	EXTRA_LDFLAGS="--sysroot=$(CURDIR)/$(OUTPUT)" \
	EXTRA_CFLAGS="-falign-functions=32 -isystem $(CURDIR)/$(OUTPUT)/include -static -mavx2 -O2"
	@$(call print_stop)
	@echo
	touch $@

usrl/uchaosbox: | $(MUSLTGZ) minz/.done
	@$(call print_start,"","")
	$(MAKELNX) -C usrl uchaosbox -j$(NCPU) \
	EXTRA_LDFLAGS="--sysroot=$(CURDIR)/$(OUTPUT)" \
	EXTRA_CFLAGS="-falign-functions=32 -isystem $(CURDIR)/$(OUTPUT)/include -static -mavx2 -O2"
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
	$(MAKELNX) CCSYSROOT="-static -mavx2" -C prnd RNG_test -j$(NCPU) \
	EXTRA_CFLAGS="-falign-functions=32 -isystem $(CURDIR)/$(OUTPUT)/include -static -mavx2 -O2" \
	EXTRA_LDFLAGS="--sysroot=$(CURDIR)/$(OUTPUT)"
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

$(VDIR)/initramfs.cpio.gz: | $(CPIOTMP)/.done
	@$(call print_start,"","")
	mkdir -p $(VDIR) &&	cd $(VDIR) && sh start.sh -U
	@$(call print_size,$@,k,KB)
	@$(call print_stop)

$(VDIR)/$(KIMG): | $(KIMG)
	cp -alLf $(KIMG) $(VDIR)/

$(VDIR)/$(QBIN): | qemu/output/$(QBIN)
	cp -alf qemu/output/* $(VDIR)/

$(VDIR)/.done:
	@$(MAKELNX) $(VDIR)/$(KIMG)
	@$(MAKELNX) $(VDIR)/$(QBIN)
	@$(MAKELNX) $(VDIR)/initramfs.cpio.gz
	touch $@

#
# RAF,TODO: makelnx w/ host pre-compilation is another story
# and the extra flags are mutually exclusive with the host's ones
#
#musl/output/lib/libglib-2.0.a:
musl/build/lib/libglib-2.0.a:
	@$(call print_start,"","")
	$(MAKELNX) HOSTCC=$(HOSTCC) MSLDIR=$(CURDIR)/musl -C musl glib -j$(NCPU)
	@$(call print_stop)

# musl/output/lib/libglib-2.0.a
glib: musl/build/lib/libglib-2.0.a

# //////////////////////////////////////////////////////////////////////////////
.PHONY: clean realclean veryclean deepclean distclean

clean: realclean
	$(MAKELNX) defconfig

realclean:
	@$(call print_start,"","Removing artifacts and cleaning virt/ folder")
	rm -rf $(ARTIFACTS) $(SDIR)/*.tmp minz/amalgamation
	rm -f musl/build/lib/libf-2.0.a
	rm -f minz/amalgamation musl/build/lib/libf-2.0.a
	rm -f musl/build/local/x86_64-linux-musl/obj_gcc/config.status
	rm -f $(shell ls -1d virt/* 2>/dev/null | grep -v start.sh ||:)
	@echo "Removing custom configuration files and links"
	rm -f .defcfg
# Protected by: test -e $lnxpath
	rm -f $(LNXPATH)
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

veryclean: realclean
	@$(call print_start,"","Cleaning ...")
	rm -rf minz/_build/ qemu/src/
	for dir in kdev usrl prnd $(LNXPATH); do $(MAKELNX) -C $$dir $@ ||:; done
# Call zig veryclean
	make -C zig $@
# Call zcmd clean
	make -C zcmd clean
# Call qemu/make.sh clean
	cd qemu && sh make.sh $@
# Call prnd/make veryclean
	for dir in bbox qemu musl; do $(MAKELNX) -C $$dir clean ||:; done
	@$(call print_stop)

deepclean: veryclean
	@$(call print_start,"","Removing everything apart from the updated repo")
	cd qemu && sh make.sh $@
	for dir in bbox musl; do $(MAKELNX) -C $$dir $@ ||:; done
	rm -rf $(MUSLTGZ) $(sort $(wildcard $(OUTPUT))) $(MAKELOG) .sync
	@$(call print_stop)

distclean: deepclean
	@$(call print_start,"","Removing everything")
	cd qemu && sh make.sh $@
	make -C zcmd $@
	rm -rf $(SDIR)/
	make -C zig $@
	@$(call print_stop)

# target: build related ////////////////////////////////////////////////////////
.PHONY: buildemu _buildemu buildsys qemu-arm64 pkg-config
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

qemu_todo_3: | musl/build/lib/libglib-2.0.a

qemu_todo_4: | qemu/src/.done

qemu_todo:
	for i in 1 2 3 4; do $(MAKELNX) qemu_todo_$$i; done

qemu: qemu_todo | zcmd/uzpack
	@$(call print_start,"","")
	cd qemu && rm -f output/$(QBIN) && sh make.sh
	sh zcmd/uzpack.sh -9 qemu/output/$(QBIN) $(QBIN).uzp
	mv -f $(QBIN).uzp qemu/output/$(QBIN)
	touch $@
	@$(call print_stop)

qemu/output/$(QBIN): qemu
	#@$(MAKELNX) qemu

_toolchain: musl/.conf bbox/.config $(KDIR)/.config | $(MUSLTGZ)

buildsys: _toolchain
	@$(call print_start,"","")
	for tg in _bzImage _busybox minz/.done kdev/$(KMOD) rngtest; do \
	  $(MAKELNX) $$tg || exit 1; done
	@$(call print_stop)

_buildemu: qemu/output/$(QBIN)
	@$(call print_stop)

buildemu: buildsys
	@$(call print_start,"","")
	@$(MAKELNX) _buildemu
	@$(call print_stop)

buildall: .sync
	@$(call print_start,"","")
	for tg in .defcfg _sources _buildemu; do \
	  $(MAKELNX) $$tg || exit 1; done; sync
	@$(call print_stop)

# targets: qemu related ////////////////////////////////////////////////////////
.PHONY: qemutest qemurset runqemu

qemurset:
	@$(call print_start,"","")
	rm -rf $(CPIOTMP)/virt $(CPIOTMP)/.done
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

