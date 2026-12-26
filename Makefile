-include config.mk

all: CFLAGS+=-g -DDebug -fsanitize=address,undefined -fno-omit-frame-pointer
all: $(MAIN)

test: CFLAGS+=-g -DDebug -fsanitize=address,undefined -fno-omit-frame-pointer
bench: CFLAGS+=-O2

release: CFLAGS+=-s -O2
release: $(MAIN)

$(MAIN): $(OBJ_FILES) $(DEPS_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS) $(INC_FLAGS) $(DEPS_LIB) $(DEPS_LINK)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@ $(INC_FLAGS)

$(DEPS_OBJ): 
	@$(MAKE) -C $(dir $(patsubst %/,%,$(dir $@)))

test: $(TEST_MAIN)
	@./$(TEST_MAIN)

$(TEST_MAIN): $(TEST_OBJ) $(DEPS_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS) $(INC_FLAGS) $(DEPS_LIB) $(DEPS_LINK)
	
$(BUILD_DIR)/$(TEST_DIR)/%.o: $(TEST_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@ $(INC_FLAGS)

bench: $(BENCH_MAIN)
	@./$(BENCH_MAIN)

$(BENCH_MAIN): $(BENCH_OBJ) $(DEPS_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -o $@ $^ $(BENCH_LIBS) $(BENCH_INC_FLAGS) $(DEPS_LIB) $(DEPS_LINK)

$(BUILD_DIR)/$(BENCH_DIR)/src/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@ $(INC_FLAGS)

$(BUILD_DIR)/$(BENCH_DIR)/%.o: $(BENCH_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@ $(BENCH_INC_FLAGS)

run: $(MAIN)
	@./$(MAIN)

debug: $(MAIN)
	@$(DEBUGGER) ./$(MAIN)

install: $(MAIN)
	@mkdir -p $(DIST_DIR)$(BINDIR)
	@mkdir -p $(DIST_DIR)$(SERVICEDIR)
	@install -Dm544 $(SERVICE) $(DIST_DIR)$(SERVICEDIR)
	@install -Dm755 $(MAIN) $(DIST_DIR)$(BINDIR)

uninstall:
	@rm -f $(BINDIR)/$(NAME)
	@rm -f $(SERVICEDIR)/$(SERVICE)

clean:
	rm -rf $(BUILD_DIR)

-include $(BUILD_DEP) $(BUILD_TEST_DEP) $(BUILD_BENCH_DEP)

.PHONY: all clean run debug test bench install uninstall release
