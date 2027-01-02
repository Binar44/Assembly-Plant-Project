# Makefile - Projektu Montownia (Systemy Operacyjne 2026/2027)

CC := gcc

CFLAGS := -std=gnu11 -D_GNU_SOURCE -Wall -Wextra -pthread -g -MMD -MP
LDFLAGS := -pthread
LDLIBS :=

SRC_DIR := src
OBJ_DIR := build
BIN_DIR := bin

# Programy uruchamiane przez fork()+exec()
PROGRAMS := dyrektor dostawca pracownik kierowca
# Moduly wspolne, linkowane do kazdego programu
COMMON_SRCS := blad.c ipcutil.c czas.c logger.c magazyn.c tasma.c

TARGETS := $(PROGRAMS:%=$(BIN_DIR)/%)
COMMON_OBJS := $(COMMON_SRCS:%.c=$(OBJ_DIR)/%.o)

all: $(TARGETS)

$(BIN_DIR)/dyrektor: $(OBJ_DIR)/parametry.o $(OBJ_DIR)/stan.o
$(BIN_DIR)/dostawca: $(OBJ_DIR)/proces.o
$(BIN_DIR)/pracownik: $(OBJ_DIR)/proces.o
$(BIN_DIR)/kierowca: $(OBJ_DIR)/proces.o

$(TARGETS): $(BIN_DIR)/%: $(OBJ_DIR)/%.o $(COMMON_OBJS) | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BIN_DIR) $(OBJ_DIR):
	mkdir -p $@

clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)

-include $(wildcard $(OBJ_DIR)/*.d)

.PHONY: all clean