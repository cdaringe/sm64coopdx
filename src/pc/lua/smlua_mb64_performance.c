#include "smlua_mb64_performance.h"

#include "game/mb64_integration.h"
#include "pc/djui/djui_fps_display.h"

static void mb64_perf_set_integer(lua_State *L, const char *name, u32 value) {
    lua_pushinteger(L, value);
    lua_setfield(L, -2, name);
}

int smlua_func_mb64_get_performance_metrics(lua_State *L) {
    if (!smlua_functions_valid_param_count(L, 0)) { return 0; }
    if (!mb64_integration_is_active()) {
        lua_pushnil(L);
        return 1;
    }

    struct Mb64IntegrationTiming timing;
    mb64_integration_get_timing(&timing);
    lua_newtable(L);
    mb64_perf_set_integer(L, "fps", djui_fps_display_get_last_fps());
    mb64_perf_set_integer(L, "frames", timing.frameSamples);
    mb64_perf_set_integer(L, "loadMs", timing.loadMs);
    mb64_perf_set_integer(L, "renderMs", timing.renderMs);
    mb64_perf_set_integer(L, "collisionMs", timing.collisionMs);
    mb64_perf_set_integer(L, "objectsMs", timing.objectsMs);
    mb64_perf_set_integer(L, "activeAreaMs", timing.activeAreaTotalMs);
    mb64_perf_set_integer(L, "areaAvgUs", timing.areaUpdateUsAvg);
    mb64_perf_set_integer(L, "areaMaxUs", timing.areaUpdateUsMax);
    mb64_perf_set_integer(L, "visualsAvgUs", timing.objectVisualsUsAvg);
    mb64_perf_set_integer(L, "visualsMaxUs", timing.objectVisualsUsMax);
    mb64_perf_set_integer(L, "e2eAvgUs", timing.e2eUsAvg);
    mb64_perf_set_integer(L, "e2eMaxUs", timing.e2eUsMax);
    mb64_perf_set_integer(L, "prepareAvgUs", timing.renderPrepareUsAvg);
    mb64_perf_set_integer(L, "prepareMaxUs", timing.renderPrepareUsMax);
    mb64_perf_set_integer(L, "prepareSamples", timing.renderPrepareSamples);
    return 1;
}
