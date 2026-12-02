.PHONY: all unpack

all: unpack

unpack:
	sh ./$@.sh

clean:

veryclean: clean
	rm -rf zig README.md LICENSE lib doc

distclean: veryclean
	rm -f zig-x86_64-linux-0.17.1.tar.xz
