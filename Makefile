PKG_CONFIG ?= $(shell which pkg-config 2>/dev/null || echo /opt/homebrew/bin/pkg-config)

CC=gcc
CFLAGS:=-Wall -Wextra -Wpedantic -MMD -MP $(shell $(PKG_CONFIG) --cflags sdl2 SDL2_ttf SDL2_image gtk+-3.0) -g -O3
LIBS:=$(shell $(PKG_CONFIG) --libs sdl2 SDL2_image SDL2_ttf gtk+-3.0) -lm

SRCS_IMAGE:=$(shell find src/images -name '*.c')
SRCS_NETWORK:=$(filter-out src/neural_network/normalize.c,$(shell find src/neural_network -name '*.c'))
SRCS_SOLVER:=$(shell find src/solver -name '*.c')
SRCS_GUI:=$(shell find src/gui -name '*.c') $(filter-out src/images/main_images.c,$(SRCS_IMAGE)) \
	$(addprefix src/neural_network/,network.c helper.c save.c normalize.c) src/solver/solver.c

OBJS_IMAGE=$(SRCS_IMAGE:src/%.c=build/%.o)
OBJS_NETWORK=$(SRCS_NETWORK:src/%.c=build/%.o)
OBJS_SOLVER=$(SRCS_SOLVER:src/%.c=build/%.o)
OBJS_GUI=$(SRCS_GUI:src/%.c=build/%.o)
OBJS_TEST=build/tests/test_data.o build/get_data/data.o build/neural_network/helper.o build/images/bitmap.o build/images/helper.o build/images/median_filter.o
OBJS_GEN_FONTS=build/gen_fonts.o build/neural_network/normalize.o build/images/helper.o build/images/median_filter.o build/images/bitmap.o
OBJS_TRAIN=build/train_data.o build/get_data/data.o build/neural_network/network.o build/neural_network/helper.o build/neural_network/save.o build/neural_network/normalize.o build/images/bitmap.o build/images/helper.o build/images/median_filter.o

INCLUDE=-Iinclude

DEPS=$(OBJS_IMAGE:.o=.d) $(OBJS_NETWORK:.o=.d) $(OBJS_SOLVER:.o=.d) $(OBJS_GUI:.o=.d) build/tests/test_data.d build/get_data/data.d build/train_data.d build/gen_fonts.d build/neural_network/normalize.d
TARGET_IMAGE=build/image
TARGET_NETWORK=build/xnor
TARGET_SOLVER=solver
TARGET_GUI=build/ui
TARGET_TEST=build/test_data_training
TARGET_TRAIN=build/train_data
TARGET_GEN_FONTS=build/gen_fonts

all: $(TARGET_IMAGE) $(TARGET_NETWORK) $(TARGET_SOLVER) $(TARGET_GUI) $(TARGET_TEST) $(TARGET_TRAIN)
network: $(TARGET_NETWORK)
image: $(TARGET_IMAGE)
gui: $(TARGET_GUI)
test: $(TARGET_TEST)
train: $(TARGET_TRAIN)
train_data: $(TARGET_TRAIN)
gen_fonts: $(TARGET_GEN_FONTS)

$(TARGET_IMAGE): $(OBJS_IMAGE)
	$(CC) $^ -o $@ $(LIBS)

$(TARGET_NETWORK): $(OBJS_NETWORK)
	$(CC) $^ -o $@ $(LIBS)

$(TARGET_SOLVER): $(OBJS_SOLVER)
	$(CC) $^ -o $@

$(TARGET_GUI): $(OBJS_GUI)
	$(CC) $^ -o $@ $(LIBS)

$(TARGET_TEST): $(OBJS_TEST)
	$(CC) $^ -o $@ $(LIBS)

$(TARGET_TRAIN): $(OBJS_TRAIN)
	$(CC) $^ -o $@ $(LIBS)

$(TARGET_GEN_FONTS): $(OBJS_GEN_FONTS)
	$(CC) $^ -o $@ $(LIBS) $(shell $(PKG_CONFIG) --libs SDL2_ttf)

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

build/tests/%.o: tests/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

clean:
	$(RM) -r build out $(TARGET_SOLVER)

format:
	clang-format -i --style='{BasedOnStyle: LLVM, ColumnLimit: 80}' src/**/*.c

-include $(DEPS)

.PHONY: all clean network image gui test train train_data gen_fonts
