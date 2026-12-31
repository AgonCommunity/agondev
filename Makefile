.DEFAULT_GOAL := all
MAKEFLAGS += --no-print-directory

### Environment
OS_NAME := $(shell uname -s | tr 'A-Z' 'a-z')
ARCH    := $(shell uname -m | tr 'A-Z' 'a-z')
EZ80ARCH := ez80-none-elf

### Directories
SRC_DIR         := ./src
RELEASE_DIR     := ./release
RELEASE_LIB_DIR := $(RELEASE_DIR)/lib
RELEASE_INC_DIR := $(RELEASE_DIR)/include
TOOL_DIR        := $(RELEASE_DIR)/bin
TAR_DIR         := ./agondev

### Tools
override CC := $(TOOL_DIR)/ez80-clang
BUILD_DIR := ./build/lib
AS :=$(TOOL_DIR)/z80-none-elf-as
AR :=$(TOOL_DIR)/z80-none-elf-ar

### Arguments
CCFLAGS := -mllvm -z80-gas-style -B$(TOOL_DIR)/z80-none-elf- -fno-integrated-as -fno-addrsig -Xclang -mdouble=64 -target $(EZ80ARCH) -Oz -mllvm -split-spill-mode=size -Wa,-march=ez80+full -I $(RELEASE_INC_DIR)
ARFLAGS := rcs
ASFLAGS := -march=ez80+full -I $(RELEASE_INC_DIR)

### Sources
C_SRCS   := $(shell find $(SRC_DIR) -type f -name '*.c'   | sed 's|^$(SRC_DIR)/||')
ASM_SRCS := $(shell find $(SRC_DIR) -type f -name '*.asm' | sed 's|^$(SRC_DIR)/||')
SRC_SRCS := $(shell find $(SRC_DIR) -type f -name '*.src' | sed 's|^$(SRC_DIR)/||')

### Objects to build - convert source paths → object file paths
OBJS := \
    $(addprefix $(BUILD_DIR)/,$(C_SRCS:.c=.o)) \
    $(addprefix $(BUILD_DIR)/,$(ASM_SRCS:.asm=.o)) \
    $(addprefix $(BUILD_DIR)/,$(SRC_SRCS:.src=.o))

# AGON LIBRARY to build
LIBAGON := $(RELEASE_LIB_DIR)/libagon.a

# Release tarball to build
RELEASE := agondev-$(OS_NAME)_$(ARCH).tar.gz

# Default rule
all: $(RELEASE)
	@echo [ Done ]

$(RELEASE): $(LIBAGON) | check-libagon

# Repackage a checked library without executing the replacement host tools.
.PHONY: package
$(RELEASE) package:
	@test -s $(LIBAGON) && test -x $(CC)
	@$(RM) -r $(TAR_DIR)
	@mkdir -p $(TAR_DIR)
	@cp -R $(RELEASE_DIR)/* $(TAR_DIR)/
	@echo [ Creating TAR binary for release ]
	@tar -zcvf $(RELEASE) $(TAR_DIR) > /dev/null 2>&1
	@$(RM) -r $(TAR_DIR)
 
# Ranlib all library objects into single AGON library
$(LIBAGON): $(OBJS) | $(RELEASE_LIB_DIR)
	@echo [ Creating AGON library ]
	@$(RM) -f $(LIBAGON)
	$(AR) $(ARFLAGS) $(LIBAGON) $(OBJS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(@D)
	$(CC) $(CCFLAGS) -c $< -o $@
# Rule for assembling all .src files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.src
	@mkdir -p $(@D)
	$(AS) $(ASFLAGS) $< -o $@
# Rule for assembling all .asm files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.asm
	@mkdir -p $(@D)
	$(AS) $(ASFLAGS) $< -o $@

$(RELEASE_LIB_DIR):
	@mkdir -p $@

.PHONY: clean
clean:
	@$(RM) -r $(RELEASE_LIB_DIR)
	@$(RM) -r ./build
	@$(RM) $(RELEASE)


.PHONY: libraries check-libagon
libraries: check-libagon

# Force every archive member into a real application link, even on incremental builds.
CHECK_MAIN := $(BUILD_DIR)/check-libagon/main.o
CHECK_SCRIPT := $(RELEASE_DIR)/config/linker.conf

# Install missing tools once before any parallel compilation or assembly.
$(CC):
	./get-tools.sh

$(OBJS) $(CHECK_MAIN): | $(CC)

$(CHECK_MAIN): tests/check-libagon/main.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CCFLAGS) -c $< -o $@

check-libagon: $(LIBAGON) $(CHECK_MAIN) $(CHECK_SCRIPT)
	@echo [ Checking all libagon.a members ]
	$(TOOL_DIR)/z80-none-elf-ld --no-gc-sections --no-undefined \
	    -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
	    -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=0 \
	    -T $(CHECK_SCRIPT) --oformat binary -o $(BUILD_DIR)/check-libagon/test.bin \
	    $(CHECK_MAIN) --whole-archive $(LIBAGON) --no-whole-archive

$(OBJS): Makefile $(wildcard $(SRC_DIR)/softfloat/*.h $(SRC_DIR)/libmath64/*.h $(SRC_DIR)/libmath/*.h $(RELEASE_INC_DIR)/*.h)
$(BUILD_DIR)/libc/strtof.o $(BUILD_DIR)/libc/strtold.o: $(SRC_DIR)/libc/parse_real.h
$(BUILD_DIR)/libc/nanoprintf.o $(BUILD_DIR)/libc/printf.o: $(SRC_DIR)/libc/nanoprintf.h

# Runtime tests use the same ABI and archive as check-libagon.
RUNTIME := build/runtime
.PHONY: runtime-tests check-runtime check-runtime-fat32
runtime-tests: $(RUNTIME)/suite.bin $(RUNTIME)/moscheck.bin

RUNTIME_DEPS := tests/runtime/mos_io.h tests/runtime/boundaries.h tests/runtime/math_cases.h \
                tests/runtime/math_vectors.h tests/runtime/integer.py tests/runtime/ctz.src
$(RUNTIME)/suite.bin: tests/runtime/main.c $(RUNTIME_DEPS) $(LIBAGON) $(CHECK_SCRIPT) Makefile | $(CC)
	@mkdir -p $(@D)
	python3 tests/runtime/integer.py $(@D)
	$(CC) $(CCFLAGS) -Wno-override-module -c $(@D)/integer.ll -o $(@D)/integer.o
	$(CC) $(CCFLAGS) -I$(@D) -Wall -Wextra -fno-builtin -c $< -o $(@D)/main.o
	$(AS) $(ASFLAGS) tests/runtime/ctz.src -o $(@D)/ctz.o
	$(TOOL_DIR)/z80-none-elf-ld --no-undefined \
	    -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
	    -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=0 \
	    -T $(CHECK_SCRIPT) --oformat binary -o $@ \
	    $(@D)/main.o $(@D)/integer.o $(@D)/ctz.o $(LIBAGON)

FAB ?= fab-agon-emulator
check-runtime: runtime-tests
	python3 tests/runtime/run.py "$(FAB)" $(RUNTIME)/suite.bin $(RUNTIME)/moscheck.bin

check-runtime-fat32: runtime-tests
	python3 tests/runtime/run.py "$(FAB)" $(RUNTIME)/suite.bin $(RUNTIME)/moscheck.bin --fat32

$(RUNTIME)/moscheck.bin: tests/runtime/moscheck.c $(LIBAGON) $(CHECK_SCRIPT) Makefile | $(CC)
	@mkdir -p $(@D)
	$(CC) $(CCFLAGS) -Wall -Wextra -fno-builtin -c $< -o $(@D)/moscheck.o
	$(TOOL_DIR)/z80-none-elf-ld --no-undefined \
	    -defsym=RAM_START=0x040000 -defsym=RAM_SIZE=0x070000 \
	    -defsym=STACKTOP=0x0B0000 -defsym=_has_exit_handler=1 \
	    -defsym=_parse_option=___arg_processing \
	    -defsym=_putchar=_putchar_arg_processing -defsym=_getchar=_getchar_arg_processing \
	    -T $(CHECK_SCRIPT) --oformat binary -o $@ $(@D)/moscheck.o $(LIBAGON)
