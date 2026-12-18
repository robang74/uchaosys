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

ARTIFACTS    := prnd/RNG_test zcmd/uzpack $(VIRT_FILES) qemu/output/ ucfg/pkg-config
ARTIFACTS    += $(KDIR_FILES) $(CONF_FILES) $(SDIR)/.done $(OUTPUT)/.done $(LNXPATH)
ARTIFACTS    += minz/amalgamation/ kdev/uckaos kdev/umkaos kdev/$(KMOD)* qemu/$(QARM)
ARTIFACTS    += bbox/busybox.elf bbox/.config cpio.cpio $(CPIOTMP)/ usrl/uchaosbox

MAKELNX      := $(MAKE) $(OPTS) -j$(NCPU)
MAKELOG      := make.log

TRGDONE      := ucfg/pkg-config $(MUSLTGZ) bbox/busybox.elf
TRGDONE      += kdev/$(KMOD) virt/initramfs.cpio.gz $(KIMG) qemu/output/$(QBIN)
TRGDONE      += usrl/uchaosbox kdev/uckaos kdev/umkaos zcmd/uzpack prnd/RNG_test

define print_size
	du -$(2)s $(1) | sed -e "s/^/size: /" -e "s/\t/ $(3) /"
endef

define print_line
	echo "$2 $1 $(shell date +%s) $2 "$@": "$^ | tee -a $(MAKELOG)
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
	$(MAKELNX) .sync

musl/.conf: | .sync $(MUSLCFGMAK)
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
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl extract_all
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
	$(MAKELNX) musl/.conf
	@touch $@

defconfig:
	rm -f .defcfg
	@$(call print_start,"","")
	@$(MAKELNX) .defcfg
	@$(call print_stop)

_sources: $(SDIR)/.done | qemu/src/.done
	@$(call print_stop)

sources: .defcfg
	@$(call print_start,"","")
	@$(MAKELNX) _$@
	@$(call print_stop)

copysrc: $(FROM)/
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
.PHONY: toolchain _toolchain

$(OUTPUT)/.done: | $(SDIR)/.done
	@$(call print_start,"","")
	$(MAKELNX) HOSTCC=$(HOSTCC) -C musl install
	@$(call print_stop)
	touch $@

$(MUSLTGZ): | $(OUTPUT)/.done musl/build/lib/libglib-2.0.a
	@$(call print_start,"","")
	rm -f $@ && tar -c $(OUTPUT)/ | $(GZIP) -1c >$@
	@echo
	@$(call print_size,$(OUTPUT)/,m,MB)
	@$(call print_size,$@,m,MB)
	@echo

musl/config.mak: | $(OUTPUT)/.done

_toolchain: musl/config.mak bbox/.config $(KDIR)/.config | $(MUSLTGZ)

toolchain:
	@$(call print_start,"","")
	@$(MAKELNX) _toolchain
	@$(call print_stop)

# target: bzImage //////////////////////////////////////////////////////////////
.PHONY: bzImage _bzImage

$(KDIR): $(SDIR)/.done
	@$(call print_start,"","")
	@test -r $@ || echo "Error: do 'make sources' before, exit 1."
	@test -r $@ && $(call print_size,$@,k,KB)

$(KDIR)/.config: $(KERNCFG) | $(KDIR)
	cp -alLf $(KERNCFG) $(KDIR)/.config ||:

$(KDIR)/.conf: $(KDIR)/.config | $(OUTPUT)/.done
	@$(call print_start,"","")
	$(MAKELNX) -C $(KDIR) olddefconfig
	touch $@

$(KDIR)/.hdrs: | $(KDIR)/.conf
	@$(call print_start,"","")
	$(MAKELNX) -C $(KDIR) INSTALL_HDR_PATH=$(CURDIR)/$(OUTPUT)/$(ARCH)-linux-musl headers_install
	touch $@

$(KIMG): $(KDIR)/.config | $(KDIR)/.hdrs $(MUSLTGZ)
	@$(call print_start,"","")
	$(MAKELNX) -C $(KDIR) all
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

bbox/.config: $(BBOXCFG) | .sync
	@$(call print_start,"","")
	cp -alLf $(BBOXCFG) bbox/.config ||:

bbox/.conf: bbox/.config
	@$(call print_start,"","")
	yes "" |  $(MAKE) $(OPTS) -j1 -C bbox oldconfig
	@$(call print_stop)
	touch $@

bbox/busybox.elf: | bbox/.conf $(OUTPUT)/.done
	rm -f $@
	@$(call print_start,"","")
	$(MAKELNX) -C bbox busybox
	@$(call print_stop)
	cp -alLf bbox/busybox $@
	@echo
	@file $@ | cut -d, -f1,2,4; $(call print_size,$@,k,KB)
	@echo

_busybox: | bbox/busybox.elf

busybox:
	@$(call print_start,"","")
	@$(MAKELNX) _busybox
	@$(call print_stop)

# target: miniz ////////////////////////////////////////////////////////////////
.PHONY: miniz

minz/amalgamation/.done: | cnfg/amalgamate.sh .sync
	@$(call print_start,"","")
	cp -alLf cnfg/amalgamate.sh minz/
	cd minz && $(OPTS) SKIPTESTS=1 sh amalgamate.sh
	touch $@

miniz: minz/amalgamation/.done
	@$(call print_stop)

# target: uchaos ///////////////////////////////////////////////////////////////
.PHONY: uchaos

$(LNXPATH): | $(KDIR)
	@$(call print_start,"","")
	ln -sf ../$(KDIR) $@

$(KDIR)/System.map: $(KIMG)

kdev/$(KMOD): $(KDIR)/System.map | $(LNXPATH) $(OUTPUT)/.done
	@$(call print_start,"","")
	CC="$(CC) -static -mavx2" $(MAKELNX) -C kdev dist
	@$(call print_stop)
	@echo
	touch $@

usrl/uchaosbox: minz/amalgamation/.done | $(OUTPUT)/.done
	@$(call print_start,"","")
	$(MAKELNX) -C usrl uchaosbox
	@$(call print_stop)
	@echo

uchaos: | $(LNXPATH) kdev/$(KMOD) minz/amalgamation/.done usrl/uchaosbox
	@$(call print_start,"","")
	@file kdev/$(KMOD) | cut -d, -f1,6-
	@file kdev/$(KMOD) | cut -d, -f2-4
	@strings kdev/$(KMOD) | grep -e "^version=" | tr '\n' ' '
	@$(call print_size,kdev/$(KMOD),b,bytes)
	@echo

# target: rngtest //////////////////////////////////////////////////////////////
.PHONY: rngtest

prnd/RNG_test: | .sync $(OUTPUT)/.done
	@$(call print_start,"","")
	[ ! -e $@.wasm ] || $(MAKE) -C prnd distclean
	$(MAKELNX) CCSYSROOT="-static -mavx2" -C prnd RNG_test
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

$(VDIR)/initramfs.cpio.gz: | $(CPIOTMP)/.done $(VDIR)/start.sh
	@$(call print_start,"","")
	mkdir -p $(VDIR) &&	cd $(VDIR) && sh start.sh -U
#	(cd $(CPIOTMP) && find . -print0 | cpio --null -ov --format=newc 2>/dev/null) | $(GZIP) -1c > $@
	@$(call print_size,$@,k,KB)
	@$(call print_stop)

$(VDIR)/$(KIMG): $(KIMG)
	cp -alLf $(KIMG) $(VDIR)/

$(VDIR)/$(QBIN): qemu/output/$(QBIN)
	cp -alf qemu/output/* $(VDIR)/

$(VDIR)/.done:
	@$(MAKELNX) $(VDIR)/$(KIMG)
	@$(MAKELNX) $(VDIR)/$(QBIN)
	@$(MAKELNX) $(VDIR)/initramfs.cpio.gz
	touch $@

musl/build/lib/libglib-2.0.a:
	@$(call print_start,"","")
	$(MAKELNX) -C musl glib

glib: musl/build/lib/libglib-2.0.a

# //////////////////////////////////////////////////////////////////////////////
.PHONY: clean realclean veryclean deepclean distclean

clean: realclean
	$(MAKELNX) defconfig

realclean:
	@$(call print_start,"","Removing artifacts and cleaning virt/ folder")
	rm -rf $(ARTIFACTS) $(SDIR)/*.tmp musl/build/lib/libf-2.0.a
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

veryclean: realclean
	@$(call print_start,"","Cleaning ...")
	rm -rf minz/_build/ qemu/src/ musl/build/local/x86_64-linux-musl/obj_glib/ #RAF, TODO
	for dir in kdev usrl prnd $(LNXPATH); do $(MAKELNX) -C $$dir $@ ||:; done
# Call zig veryclean
	make -C zig $@
# Call zcmd clean
	make -C zcmd clean
# Call qemu/make.sh clean
	cd qemu && sh make.sh $@
# Call prnd/make veryclean
	for dir in bbox qemu musl; do $(MAKELNX) -C $$dir clean ||:; done

deepclean: veryclean
	@$(call print_start,"","Removing everything apart from the updated repo")
# Call qemu/make.sh veryclean
	cd qemu && sh make.sh $@
	for dir in bbox musl; do $(MAKELNX) -C $$dir $@ ||:; done
	rm -rf $(MUSLTGZ) $(sort $(wildcard $(OUTPUT))) $(MAKELOG) .sync

distclean: deepclean
	@$(call print_start,"","Removing everything")
	cd qemu && sh make.sh $@
	make -C zcmd $@
	rm -rf $(SDIR)/
	make -C zig $@

# target: build related ////////////////////////////////////////////////////////
.PHONY: buildemu _buildemu buildsys qemu-arm64 qemu_todo
.PHONY: qemu_todo_1 qemu_todo_2 qemu_todo_3 qemu_todo_4

ucfg/pkg-config: | .sync
	@$(call print_start,"","")
	cd ucfg && $(HOSTCC) $(EXTRA_CFLAGS) -o pkg-config main_posix.c -s -O1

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

qemu_todo_1: | $(MUSLTGZ)

qemu_todo_2: | minz/amalgamation/.done

qemu_todo_3: | ucfg/pkg-config

qemu_todo_4: | qemu/src/.done

qemu_todo:
	for i in 1 2 3 4; do $(MAKELNX) qemu_todo_$$i; done

make_qemu_bin: qemu_todo | zcmd/uzpack
	@$(call print_start,"","")
	cd qemu && rm -f output/$(QBIN) && sh make.sh
	sh zcmd/uzpack.sh -9 qemu/output/$(QBIN) $(QBIN).uzp
	mv -f $(QBIN).uzp qemu/output/$(QBIN)
	touch $@
	@$(call print_stop)

qemu/output/$(QBIN):
	@$(MAKELNX) make_qemu_bin

_buildemu: qemu/output/$(QBIN)
	@$(call print_stop)

buildsys: _toolchain
	@$(call print_start,"","")
	for tg in glib _bzImage _busybox miniz kdev/$(KMOD) rngtest; do \
	  $(MAKELNX) $$tg || exit 1; done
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
	$(MAKELNX) install

qemutest: | $(VDIR)/.done
	@$(call print_start,"","Prepare and start a self-hosting KVM")
	rm -rf $(CPIOTMP)/virt/
	sh cpio.sh -c
	cp -arf virt/ $(CPIOTMP)/
	cd virt && $(ENV_VARS) KARGS="UCTEST=9" sh start.sh -uqm64 -M q35

runqemu: | $(VDIR)/.done
	@$(call print_start,"","Prepare and start the KVM 64MB machine")
	cd virt && $(ENV_VARS) sh start.sh -qm64 -M q35

# targets: userland TNGs ///////////////////////////////////////////////////////

urng:
	@$(MAKELNX) -C kdev $@ -j1

urngclean:
	@$(MAKELNX) -C kdev $@

