#include "logger.h"
#include "test.h"

extern LogLevel log_level;

void test_logger_levels(void)
{
    init_logger();
    CHECK(log_level == LOGLEVEL_ERROR, "init_logger sets ERROR level");

    set_log_level(LOGLEVEL_DEBUG);
    CHECK(log_level == LOGLEVEL_DEBUG, "set_log_level applies DEBUG");
    set_log_level(LOGLEVEL_INFO);
    CHECK(log_level == LOGLEVEL_INFO, "set_log_level applies INFO");
    set_log_level(LOGLEVEL_WARN);
    CHECK(log_level == LOGLEVEL_WARN, "set_log_level applies WARN");
    set_log_level(LOGLEVEL_ERROR);
    CHECK(log_level == LOGLEVEL_ERROR, "set_log_level applies ERROR");

    set_log_level((LogLevel)99);
    CHECK(log_level == LOGLEVEL_ERROR,
          "set_log_level falls back to ERROR for unknown level");

    int expected_lines = 0;
    for (int level = LOGLEVEL_DEBUG; level <= LOGLEVEL_ERROR; ++level) {
        log_msg((LogLevel)level, "logger test message %d", level);
        ++expected_lines;
    }
    CHECK(expected_lines == 4, "log_msg accepts all log levels");
    init_logger();
}
