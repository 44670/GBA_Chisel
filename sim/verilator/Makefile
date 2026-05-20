TOP := GbaTop
OBJ_DIR := obj_dir
VERILOG := ../../generated/GbaTop.v
RUNNER := runner.cpp
BIN := gba-chisel-run

PNG_CFLAGS := $(shell pkg-config --cflags libpng)
PNG_LIBS := $(shell pkg-config --libs libpng)

.PHONY: all clean

all: $(BIN)

$(BIN): $(VERILOG) $(RUNNER)
	verilator --cc $(VERILOG) --exe $(RUNNER) --top-module $(TOP) \
		--Mdir $(OBJ_DIR) -CFLAGS "-std=c++17 $(PNG_CFLAGS)" \
		-LDFLAGS "$(PNG_LIBS)"
	$(MAKE) -C $(OBJ_DIR) -f V$(TOP).mk
	cp $(OBJ_DIR)/V$(TOP) $(BIN)

clean:
	rm -rf $(OBJ_DIR) $(BIN)
