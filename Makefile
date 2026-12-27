TARGET = StormBoss
OBJS = main.o
CFLAGS = -O2 -G0 -Wall -std=gnu99
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Storm Boss
LIBS = -lpspctrl
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
