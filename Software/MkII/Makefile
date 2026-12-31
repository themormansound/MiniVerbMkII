TARGET = MiniVerbMkII
LIBDAISY_DIR ?= deps/libDaisy
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
APP_TYPE ?= BOOT_QSPI
OPT = -O2
CLOUD = vendor/CloudSeed
CPP_SOURCES = src/main.cpp src/cloud.cpp $(CLOUD)/FastSin.cpp $(CLOUD)/AudioLib/Biquad.cpp $(CLOUD)/AudioLib/ShaRandom.cpp $(CLOUD)/AudioLib/ValueTables.cpp $(CLOUD)/Utils/Sha256.cpp
C_INCLUDES += -I$(CLOUD)
include $(SYSTEM_FILES_DIR)/Makefile
