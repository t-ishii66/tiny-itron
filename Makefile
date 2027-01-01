# Top-level Makefile for tiny-itron
#
# v0.1.0 rewrite in progress: only i386/ is built for now.  kernel/ and
# lib/ are added back as the rewrite reaches them.

all:
	$(MAKE) -C i386

clean:
	$(MAKE) -C i386 clean

.PHONY: all clean
