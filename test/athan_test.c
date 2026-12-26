#include "athan.h"
#include "test.h"

void test_athan_muted(void)
{
    Athan_ctx athan = {0};
    athan.status = ATHAN_MUTED;

    CHECK(init_athan(&athan) == 0, "init_athan succeeds when muted");
    CHECK(athan.status == ATHAN_MUTED, "init_athan keeps muted status");
    CHECK(start_athan(&athan) == 0, "start_athan succeeds when muted");
    CHECK(athan.status == ATHAN_MUTED, "start_athan keeps muted status");
    CHECK(stop_athan(&athan) == 0, "stop_athan succeeds when muted");
    CHECK(reset_athan(&athan) == 0, "reset_athan succeeds when muted");
    CHECK(toggle_athan(&athan) == 0, "toggle_athan succeeds when muted");
    CHECK(athan.status == ATHAN_MUTED, "toggle_athan keeps muted status");
}
