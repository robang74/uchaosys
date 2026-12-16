# Define the base module name here
MODULE_NAME := uchaos_dev

obj-m += $(MODULE_NAME).o

# Add GDB flags to force symbol generation during compilation
EXTRA_CFLAGS += -g0 -O2 -Wall -fstack-protector -s
# not yet supported -ftrivial-auto-var-init=zero

# Automatically create dependencies by c code files
EXTRA_CFLAGS += -mavx2 -MD -falign-functions=32
-include $(sources:.c=.d)

KERNVER ?= $(shell uname -r)

# Point to your compiled kernel source or headers
KO_FILE := $(MODULE_NAME).ko
KDIR    := linux-kernel
PWD     := $(shell pwd)

$(KDIR)/System.map:
	@echo "ERROR: file '$(KDIR)/System.map' is required, exit 1."; exit 1

KMAP := $(KDIR)/System.map System.map
ADDR := 0x$(shell grep " _credit_init_bits" $(KMAP) 2>/dev/null |\
            tail -n1 | cut -d' ' -f1 | cut -d: -f2)
ccflags-y += -D_CREDIT_INIT_ADDR=$(ADDR)

KCFG  := $(KDIR)/.config .config
KASLR := $(shell grep "CONFIG_RANDOMIZE_BASE=y" $(KCFG) 2>/dev/null)
ifneq ($(KASLR),)
	KASLR := 1
	ccflags-y += -D_KASLR_ENABLED=1
else
	KASLR := 0
	ccflags-y += -D_KASLR_ENABLED=0
endif

PRINTK := 0x$(shell grep -w "_printk" $(KMAP) 2>/dev/null |\
             tail -n1 | cut -d' ' -f1 | cut -d: -f2)
ccflags-y += -D_STATIC_PRINTK=$(PRINTK)

ccflags-y += $(CFLAGS) $(EXTRA_CFLAGS)
ldflags-y += $(LDFLAGS)"

################################################################################
.PHONY: all urng dist sign clean veryclean deepclean distclean

# s=$$(sha1sum kdev/u??ao? | cut -f1 -d' ' | sort);
# a=$$(echo "$$s" | uniq | wc -l); b=$$(echo "$$s" | wc -l)
# printf "sha1sum uniques: %d of %d\n" $$a $$b

TARGETS := uccaos uckaos uckaox uctaos uctaox
TARGETS += umcaos umkaos umkaox umtaos umtaox
TARGETS += urcaos urkaos urkaox urtaos urtaox
TARGETS += x4cha8t

define list_targets
	@printf "\nListing 'urng' targets:\n"
	@for f in $(TARGETS) umkaosh; do ls -al $$f; \
  	sha1sum $$f | grep -v /.conf | sed -e "s/^/      /"; done
	@echo
endef

$(KDIR)/.conf:
	$(MAKE) -C $(KDIR) olddefconfig
	touch $@

all: $(TARGETS) $(KDIR)/.conf
	$(call list_targets)
	@echo
	@echo ">>> _CREDIT_INIT_ADDR=$(ADDR) w/ KASLR=$(KASLR),$(PRINTK)"
	$(MAKE) $(OPTS) -C $(KDIR) M=$(PWD) modules_prepare modules

urng: $(TARGETS)
	$(call list_targets)

dist: all
	@echo "Stripping debug symbols from uchaos_dev.ko..."
	strip --strip-debug $(KO_FILE)
#	@echo "Compressing with gzip -9 ... "
#	gzip -9 -c $(KO_FILE) > $(KO_FILE).gz
	@printf "Final size: \n"
	@du -b $(KO_FILE) uckaos umkaos | tr '\t' ' ' | sed -e "s/^/  /"
	@echo

sign: all
	@echo "Signing the kernel module requires root priviledges"
	sudo /usr/src/linux-headers-$(KERNVER)/scripts/sign-file sha256 /var/lib/shim-signed/mok/MOK.priv /var/lib/shim-signed/mok/MOK.der $(KO_FILE) && modinfo $(KO_FILE)
	@echo ""
	@echo "The signature is valid only if it is enrolled in UEFI"
	@echo "Check the signature with 'sudo mokutil --list-enrolled'"

%.ko: %.o

%.o: %.c %.h

#0 # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # #

RNDTSC ?= ../prnd/RNG_test stdin64 -tlmax 8M
GRP ?= grep --color=always
T ?= urtaox

define preptesting
	rm -f $1 uchaos_tbl.h; \
  { make $1 | $(GRP) Prep; } 2>/dev/null  || exit 1; \
  { ./$1 24 2>/dev/null | $(RNDTSC) 2>&1; }| tee >&2 |\
       $(GRP) FAIL && exit 1 ||:
endef

ifeq ($(ASAN),1)
	ASAN := -fsanitize=address -g -fno-omit-frame-pointer
endif

define compile
	@printf "\nCompiling $1 ...\n"
	$(OPTS) $(CC) -O2 -s $2 -I../usrl -Wall -Wextra -Wpedantic \
	  -flto -Wl,--build-id=none -D_CMDNAME=$1 $3 $(ASAN) -o $1
endef

preptest:
	@$(call preptesting,$(T))

prepfull:
	@printf "\nDoing prepfull $@ ...\n\n"
	@for i in $$(seq 1 128); do $(call preptesting,$(T)); done

umkaosh: umkaos.c uchaos_seq.h uchaos_seq.c
	$(call compile,$@,$<,-D_MAKE_TBL -D_USE_FNCS)

uchaos_tbl.h: umkaosh
	@printf "\nPreparing $@ ...\n\n"
	./$<  > $@
	sha1sum $@

asantest:
	ASAN=1 make clean urng
	@printf "\nExecuting $@ runs ...\n\n"
	for i in $$(ls -1 u??ao?); do ./$$i 24 >/dev/null || break; done

x4cha8t: x4cha8t.c uchaos_seq.c uchaos_dev.h uchaos_tbl.h
	$(call compile,$@,$<,) # -O3 -D_DO_QUICK -D_USE_MTBL
	sha1sum $@

#1 # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # #

uccaos: uckaos.c uchaos_dev.h
	$(call compile,$@,$<,)

uckaos: uckaos.c uchaos_dev.h
	$(call compile,$@,$<,-D_USE_MLTP)

uckaox: uckaos.c uchaos_dev.h uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MLTP -D_USE_MM4W)

uctaos: uckaos.c uchaos_dev.h uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MTBL)

uctaox: uckaos.c uchaos_dev.h uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MTBL -D_USE_MM4W)

#2 # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # #

umcaos: umkaos.c uchaos_seq.h uchaos_seq.c
	$(call compile,$@,$<,-D_USE_FNCS)

umkaos: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_FNCS -D_USE_MLTP)

umkaox: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_FNCS -D_USE_MLTP -D_USE_MM4W)

umtaos: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_FNCS -D_USE_MTBL)

umtaox: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_FNCS -D_USE_MTBL -D_USE_MM4W)

#3 # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # #

urcaos: umkaos.c uchaos_seq.h uchaos_seq.c
	$(call compile,$@,$<,)

urkaos: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MLTP)

urkaox: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MLTP -D_USE_MM4W)

urtaos: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MTBL)

urtaox: umkaos.c uchaos_seq.h uchaos_seq.c uchaos_tbl.h
	$(call compile,$@,$<,-D_USE_MTBL -D_USE_MM4W)

#4 # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # # #

urngclean:
	rm -f $(TARGETS) uchaos_tbl.h umkaosh $(KO_FILE)*

clean: urngclean
	$(MAKE) -C $(KDIR) M=$(PWD) clean ||:

veryclean: clean
deepclean: veryclean
distclean: deepclean

