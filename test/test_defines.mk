include ../../makefile.inc
MACHINE = $(shell $(CC) -dumpmachine)

SRCDIR = $(realpath ../../src)
OBJDIR = $(realpath ../../output/$(MACHINE)/coverage)
INCDIR = $(realpath ../../include ../../include_priv ../include ../common)
MOCK_SRCDIR = $(realpath ../common)

HEADERS = $(wildcard $(INCDIR)/*.h)
SOURCES = $(wildcard $(SRCDIR)/*.c) \
		  $(wildcard $(MOCK_SRCDIR)/*.c)

CFLAGS += -Werror -Wall -Wextra -Wno-attributes\
		  --std=gnu99 -fPIC -g3 -Wmissing-declarations \
		  $(addprefix -I ,$(INCDIR)) -I$(OBJDIR)/.. \
		  -fkeep-inline-functions -fkeep-static-functions \
		  -Wno-format-nonliteral \
		  $(shell pkg-config --cflags cmocka) -pthread -DUNIT_TEST \
		  -DSAHTRACES_ENABLED -DSAHTRACES_LEVEL=500 -DMOD_DIR='"$(realpath ../../output/$(MACHINE)/)"' \
		  -DSTORAGE_MOUNT_DIR_GROUP="\"root\""\
		  -DSTORAGE_MOUNT_DIR_USER="\"root\""
		  
ifeq ($(CONFIG_AMX_TR140_STORAGE_SERVICE_FOLDER_AUTO_ADD_USB_DEVICES_ROOT), y) 
CFLAGS +=  -DSTORAGE_FEATURE_FOLDER_AUTO_ADD_DEVICE_ROOT
endif
ifeq ($(CONFIG_AMX_TR140_STORAGE_SERVICE_ENABLE_NTFS_3G), y) 
CFLAGS +=  -DNTFS_3G
endif

LDFLAGS += -fkeep-inline-functions -fkeep-static-functions \
		   $(shell pkg-config --libs cmocka) \
		   -lamxb -lamxc -lamxd -lamxo -lamxp -lamxm -lamxut -lamxj -ldl -lsahtrace -lnetmodel -lpthread -lbsd
