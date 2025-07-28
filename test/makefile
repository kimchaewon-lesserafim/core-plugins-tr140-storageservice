PKG_CONFIG_LIBDIR := /usr/lib/pkgconfig:/lib/pkgconfig:/usr/lib/x86_64-linux-gnu/pkgconfig:$(PKG_CONFIG_LIBDIR)
MACHINE = $(shell $(CC) -dumpmachine)
SUBDIRS := $(wildcard tr140_storageservice_*)
MODDIRS := $(wildcard common/mod-*)
OBJDIR = ../output/$(MACHINE)/coverage
COVERREPORT = report

run: $(OBJDIR)/ | mod-smb-amx
	sudo mkdir -p /etc/ksmbd
	sudo mkdir -p /mnt/KINGSTON
	sudo cp common/ksmbd.sh /etc/init.d/ksmbd
	@for dir in $(MODDIRS); do make -C $$dir || exit -1; done
	@for dir in $(SUBDIRS); do make -C $$dir $@  || exit -1; done
	@for dir in $(MODULES_DIR); do make -C $$dir/tests $@ || true; done
	@rm -rf $(OBJDIR)/test* $(OBJDIR)/dummy* $(OBJDIR)/common* $(OBJDIR)/mock*
	@for dir in $(MODDIRS); do make -C $$dir clean || exit -1; done

clean:
	rm -rf $(OBJDIR)
	rm -rf $(OBJDIR)/$(COVERREPORT)
	sudo rm -rf /mnt/KINGSTON
	sudo rm -rf /etc/init.d/ksmbd
	@for dir in $(MODDIRS); do make -C $$dir clean || exit -1; done
	find .. -name "run_test" -delete

coverage: $(OBJDIR)/$(COVERREPORT)/
	@cd $(OBJDIR) && \
	for i in $$(find . -type f -iname "*.o"); do \
		gcov -c -b -f --long-file-names --preserve-paths $$i > /dev/null; \
	done
	@cd $(OBJDIR) && for i in $$(find . -name "*.h.gcov"); do rm $$i > /dev/null; done
	cd $(OBJDIR) && gcovr -k -p -r ../../.. -s -g --html --html-details -o ./$(COVERREPORT)/index.html
	cd $(OBJDIR) && gcovr -k -p -r ../../.. -s -g | tee ./$(COVERREPORT)/gcovr_summary.txt

$(OBJDIR)/:
	mkdir -p $@

$(OBJDIR)/$(COVERREPORT)/:
	mkdir -p $@

mod-smb-amx:
	make -C ../mod-smb-amx/src all

.PHONY: run clean coverage
