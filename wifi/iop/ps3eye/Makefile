IOP_BIN = ps3eye.irx
IOP_OBJS = ps3eye_irx.o imports.o
IOP_INCS = -I.
all: $(IOP_BIN)
obj/imports.o: irx_imports.h
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.iopglobal
