CC?=gcc
NAME=prayer-notify
DEBUGGER?=gdb
TEST_NAME=testrunner
BENCH_NAME=benchrunner

SRC_DIR=src
BUILD_DIR=build
DEPS_DIR=thirdparty
TEST_DIR=test
BENCH_DIR=bench

DEPS=$(wildcard ${DEPS_DIR}/*)
DEPS_SRC=$(patsubst ${DEPS_DIR}/%,%,${DEPS})
DEPS_OBJ=$(foreach DEPS_FILES,${DEPS_SRC},${DEPS_DIR}/${DEPS_FILES}/${BUILD_DIR}/lib${DEPS_FILES}.a)
DEPS_LINK=$(patsubst %,-l%,${DEPS_SRC})
DEPS_LIB=$(patsubst %,-L%,${DEPS_DIR}/${DEPS_SRC}/${BUILD_DIR})

BUILD_DEP=$(wildcard ${BUILD_DIR}/*.d)
BUILD_TEST_DEP=$(wildcard ${BUILD_DIR}/${TEST_DIR}/*.d)
BUILD_BENCH_DEP=$(wildcard ${BUILD_DIR}/${BENCH_DIR}/*.d ${BUILD_DIR}/${BENCH_DIR}/src/*.d)

VERSION:=$(shell git describe --tags --always --dirty 2>/dev/null || echo "1.0.0")

PKG_DEPS=libnotify
PKG_FLAGS:=$(shell pkg-config --cflags $(PKG_DEPS))
PKG_LIBS:=$(shell pkg-config --libs $(PKG_DEPS))

INC_FLAGS=-Iinclude $(PKG_FLAGS) -I$(DEPS_DIR)
LIBS=-lm -lcjson $(PKG_LIBS)

CFLAGS=-Wall -Wextra -Wpedantic -DAPP_VERSION=\"$(VERSION)\" -Wno-unused-variable $(PKG_FLAGS) -DDAEMON_SYSTEMD -std=c11 -MP -MMD

SRC_FILES=$(shell find $(SRC_DIR) -name '*.c')
OBJ_FILES=$(SRC_FILES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
MAIN=$(BUILD_DIR)/${NAME}

TEST_SRC=$(shell find $(TEST_DIR) -name '*.c')
TEST_OBJ=$(TEST_SRC:$(TEST_DIR)/%.c=$(BUILD_DIR)/$(TEST_DIR)/%.o) $(filter-out $(BUILD_DIR)/main.o,$(OBJ_FILES))
TEST_MAIN=$(BUILD_DIR)/$(TEST_DIR)/$(TEST_NAME)

TEST_INC_FLAGS=-Iinclude $(PKG_FLAGS) -I$(DEPS_DIR) -I$(TEST_DIR)
TEST_LIBS=-lm -lcjson $(PKG_LIBS)

BENCH_SRC=$(shell find $(BENCH_DIR) -name '*.c')
BENCH_SRC_OBJ=$(SRC_FILES:$(SRC_DIR)/%.c=$(BUILD_DIR)/$(BENCH_DIR)/src/%.o)
BENCH_OBJ=$(BENCH_SRC:$(BENCH_DIR)/%.c=$(BUILD_DIR)/$(BENCH_DIR)/%.o) $(filter-out $(BUILD_DIR)/$(BENCH_DIR)/src/main.o,$(BENCH_SRC_OBJ))
BENCH_MAIN=$(BUILD_DIR)/$(BENCH_DIR)/$(BENCH_NAME)

BENCH_INC_FLAGS=-Iinclude $(PKG_FLAGS) -I$(DEPS_DIR) -I$(BENCH_DIR)
BENCH_LIBS=-lm -lcjson $(PKG_LIBS)

PREFIX=/usr
BINDIR=$(PREFIX)/bin
DESTDIR=

SERVICE=$(NAME).service
SERVICEDIR=$(PREFIX)/lib/systemd/user
