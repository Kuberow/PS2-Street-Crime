EE_BIN = STREETCRIME.ELF
EE_OBJS = src/main.o
EE_LIBS = -L$(GSKIT)/lib -lpad -lgskit -ldmakit -lm
EE_INCS = -I$(GSKIT)/include -I$(PS2SDK)/ports/include
EE_CFLAGS = -O2 -G0 -Wall -Wextra

all: $(EE_BIN)

clean:
	rm -f $(EE_OBJS) $(EE_BIN)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
