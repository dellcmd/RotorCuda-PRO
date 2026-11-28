#---------------------------------------------------------------------
# Makefile for Rotor (with destructive but safe clean)
#
# Author : Jean-Luc PONS (base)
# Patch  : destructive clean with safety checks
#---------------------------------------------------------------------

SRC = Base58.cpp IntGroup.cpp Main.cpp Bloom.cpp Random.cpp Sort.cpp \
      Timer.cpp Int.cpp IntMod.cpp Point.cpp SECP256K1.cpp \
      Rotor.cpp GPU/GPUGenerate.cpp hash/ripemd160.cpp \
      hash/sha256.cpp hash/sha512.cpp hash/ripemd160_sse.cpp \
      hash/sha256_sse.cpp hash/keccak160.cpp GmpUtil.cpp CmdParse.cpp \
      AutoMode.cpp

gpu        ?= 1
OBJDIR = obj

ifdef gpu

OBJET = $(addprefix $(OBJDIR)/, \
        Base58.o IntGroup.o Main.o Bloom.o Random.o Sort.o Timer.o Int.o \
        IntMod.o Point.o SECP256K1.o Rotor.o GPU/GPUGenerate.o \
        hash/ripemd160.o hash/sha256.o hash/sha512.o \
        hash/ripemd160_sse.o hash/sha256_sse.o hash/keccak160.o \
        GPU/GPUEngine.o GmpUtil.o CmdParse.o \
        AutoMode.o)

else

OBJET = $(addprefix $(OBJDIR)/, \
        Base58.o IntGroup.o Main.o Bloom.o Random.o Sort.o Timer.o Int.o \
        IntMod.o Point.o SECP256K1.o Rotor.o GPU/GPUGenerate.o \
        hash/ripemd160.o hash/sha256.o hash/sha512.o \
        hash/ripemd160_sse.o hash/sha256_sse.o hash/keccak160.o \
        GmpUtil.o CmdParse.o \
        AutoMode.o)

endif

GRP_SIZE   ?= 1024
GROUPS_PER_STEP ?= 4
MAXRREG    ?= 128
GPU_ARCH   ?= -gencode=arch=compute_89,code=sm_89

CXX        ?= g++-12
CXXCUDA    ?= g++-12
NVCC       ?= nvcc
CUDA       ?= $(shell if [ -d /usr/local/cuda ]; then echo /usr/local/cuda; else echo /usr; fi)
CUDA_INC   ?= $(CUDA)/include
CUDA_LIB   ?= $(shell if [ -d $(CUDA)/lib64 ]; then echo $(CUDA)/lib64; else echo /usr/lib/x86_64-linux-gnu; fi)
# nvcc requires joint notation w/o dot, i.e. "7.5" -> "75"
ccap       = $(shell echo $(CCAP) | tr -d '.')

TUNING_DEFS = -DGRP_SIZE=$(GRP_SIZE) -DGROUPS_PER_STEP=$(GROUPS_PER_STEP)

ifdef gpu
ifdef debug
CXXFLAGS   = -DWITHGPU $(TUNING_DEFS) -include cstdint -m64 -march=native -Wno-write-strings -g -I. -I$(CUDA_INC)
else
CXXFLAGS   = -DWITHGPU $(TUNING_DEFS) -include cstdint -m64 -O3 -march=native -Wno-write-strings -I. -I$(CUDA_INC)
endif
LFLAGS     = -lgmp -lpthread -L$(CUDA_LIB) -lcudart
else
ifdef debug
CXXFLAGS   = $(TUNING_DEFS) -include cstdint -m64 -march=native -Wno-write-strings -g -I. -I$(CUDA_INC)
else
CXXFLAGS   = $(TUNING_DEFS) -include cstdint -m64 -O3 -march=native -Wno-write-strings -I. -I$(CUDA_INC)
endif
LFLAGS     = -lgmp -lpthread
endif

#--------------------------------------------------------------------
.PHONY: all clean distclean veryclean

all: RotorCuda-PRO

ifdef gpu
ifdef debug
$(OBJDIR)/GPU/GPUEngine.o: GPU/GPUEngine.cu GPU/GPUEngine.h GPU/GPUCompute.h GPU/GPUMath.h GPU/GPUHash.h
	$(NVCC) -G -maxrregcount=0 --ptxas-options=-v --compile --compiler-options -fPIC -ccbin $(CXXCUDA) -m64 -g $(TUNING_DEFS) -I$(CUDA_INC) $(GPU_ARCH) -o $(OBJDIR)/GPU/GPUEngine.o -c GPU/GPUEngine.cu
else
$(OBJDIR)/GPU/GPUEngine.o: GPU/GPUEngine.cu GPU/GPUEngine.h GPU/GPUCompute.h GPU/GPUMath.h GPU/GPUHash.h
	$(NVCC) -maxrregcount=$(MAXRREG) --ptxas-options=-v --compile --compiler-options -fPIC,-O3,-march=native -ccbin $(CXXCUDA) -m64 -O3 -Xptxas -O3 $(TUNING_DEFS) -I$(CUDA_INC) $(GPU_ARCH) -o $(OBJDIR)/GPU/GPUEngine.o -c GPU/GPUEngine.cu
endif
endif

$(OBJDIR)/%.o : %.cpp
	$(CXX) $(CXXFLAGS) -o $@ -c $<

RotorCuda-PRO: $(OBJET)
	@echo Making RotorCuda-PRO...
	$(CXX) $(OBJET) $(LFLAGS) -o RotorCuda-PRO

$(OBJET): | $(OBJDIR) $(OBJDIR)/GPU $(OBJDIR)/hash

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(OBJDIR)/GPU: $(OBJDIR)
	cd $(OBJDIR) &&	mkdir -p GPU

$(OBJDIR)/hash: $(OBJDIR)
	cd $(OBJDIR) && mkdir -p hash

# -------------------------------------------------------------------
# Destructive clean: delete obj dir completely and remove Rotor binary
# with safety checks to avoid accidental rm -rf /
clean:
	@echo "Running destructive clean: deleting $(OBJDIR) and Rotor (if present)..."
	@sh -c '\
		if [ -z "$(OBJDIR)" ] || [ "$(OBJDIR)" = "/" ] || [ "$(OBJDIR)" = "." ]; then \
			echo "ERROR: unsafe OBJDIR=$(OBJDIR) — aborting clean"; exit 1; \
		fi; \
		# If OBJDIR exists, remove it entirely (recursively) \
		if [ -d "$(OBJDIR)" ]; then \
			echo "Removing directory: $(OBJDIR)"; rm -rf "$(OBJDIR)"; \
		else \
			echo "OBJDIR $(OBJDIR) does not exist, skipping rm -rf"; \
		fi; \
		# Remove binary if present \
		if [ -f "RotorCuda-PRO" ]; then echo "Removing : RotorCuda-PRO"; rm -f RotorCuda-PRO; else echo "No RotorCuda-PRO found"; fi; \
		# Recreate minimal obj tree for next build \
		mkdir -p "$(OBJDIR)"; mkdir -p "$(OBJDIR)"/GPU; mkdir -p "$(OBJDIR)"/hash; \
		echo "Destructive clean complete."; \
	'

# distclean removes also temporary directories (keeps safe check)
distclean: clean
	@echo "Distclean: ensuring $(OBJDIR) is fully reset..."
	@sh -c '\
		if [ -z "$(OBJDIR)" ] || [ "$(OBJDIR)" = "/" ] || [ "$(OBJDIR)" = "." ]; then \
			echo "Refusing to distclean: unsafe OBJDIR=$(OBJDIR)"; exit 1; \
		fi; \
		rm -rf "$(OBJDIR)"; \
		mkdir -p "$(OBJDIR)"/GPU "$(OBJDIR)"/hash; \
		echo "Distclean complete."; \
	'

veryclean: distclean
	@echo "Very clean: removing also binary"
	@rm -f RotorCuda-PRO

# -------------------------------------------------------------------
