/* =============================================================================
 * config_diff.cpp —— 配置热更服务
 *
 * 业务行为：
 *   1. 值班线程把差异文件整段读进缓冲，逐行切出覆盖项；
 *   2. 解析合同：parse_override 负责单行覆盖项，行内没有 '=' 分隔符
 *      时按解析合同上报 ConfigError（std::runtime_error）；
 *   3. 应用合同：apply_overrides 把差异逐条套用到运行时配置上。
 *      热更路径对上层承诺 noexcept——热更期间流量不断，绝不向调用方
 *      抛出任何异常；
 *   4. 值班入口 hot_reload：读差异、套用差异，全程在值班帧内完成。
 * ============================================================================= */
#include <cstdio>       /* printf/setvbuf */
#include <cstdlib>      /* atoi */
#include <stdexcept>    /* runtime_error */
#include <string>       /* string */
#include <vector>       /* vector */

/* 一条运行时覆盖项 */
struct ConfigDiff {
    std::string key;
    std::string value;
};

/* 运行时配置：热更套用的目标 */
struct RuntimeConfig {
    int rpc_timeout_ms;
    int bus_buffer_slots;
};
static RuntimeConfig g_runtime = {1000, 32};

/* 解析单行覆盖项：key=value。行内缺 '=' 分隔符时按合同上报 */
static ConfigDiff parse_override(const std::string &line) {
    std::string::size_type eq = line.find('=');
    if (eq == std::string::npos)
        throw std::runtime_error("override line without key=value: " + line);
    return ConfigDiff{line.substr(0, eq), line.substr(eq + 1)};
}

/* 把差异套用到运行时配置：热更路径，对上层承诺 noexcept */
static void apply_overrides(const std::vector<std::string> &lines) noexcept {
    for (const std::string &line : lines) {
        ConfigDiff diff = parse_override(line);
        if (diff.key == "rpc.timeout_ms")
            g_runtime.rpc_timeout_ms = std::atoi(diff.value.c_str());
        else if (diff.key == "bus.buffer_slots")
            g_runtime.bus_buffer_slots = std::atoi(diff.value.c_str());
        std::printf("apply: %s = %s (timeout_ms=%d, buffer_slots=%d)\n",
                    diff.key.c_str(), diff.value.c_str(),
                    g_runtime.rpc_timeout_ms, g_runtime.bus_buffer_slots);
    }
}

/* 差异文件读取：本轮 staged 的覆盖行 */
static std::vector<std::string> read_diff_lines() {
    return {
        "rpc.timeout_ms=3000",
        "bus.buffer_slots=64",
        "cache.hot_rank",           /* 本轮 staged 的差异行 */
    };
}

/* 热更值班入口：读差异、套用差异 */
static void hot_reload(const char *staged_path) {
    const int revision = 7;         /* 本轮热更版本号（值班帧的现场记录） */
    std::vector<std::string> lines = read_diff_lines();
    std::printf("reload: revision %d, %zu override lines staged in %s\n",
                revision, lines.size(), staged_path);
    apply_overrides(lines);
    std::printf("reload: revision %d applied\n", revision);
}

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲：自述逐行落袋 */
    std::printf("main: runtime on duty (timeout_ms=%d, buffer_slots=%d)\n",
                g_runtime.rpc_timeout_ms, g_runtime.bus_buffer_slots);
    std::printf("main: watching conf/override.diff for hot reload\n");
    hot_reload("conf/override.diff");
    std::printf("main: reload worker idle\n");
    return 0;
}
