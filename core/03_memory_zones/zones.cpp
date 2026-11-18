// zones.cpp —— 五大内存分区实测：打印每区代表变量的地址并归区
// macOS (arm64) 实测布局：栈 0x16…（最高）> 堆 > 全局静态 0x102…__DATA > 常量/代码 0x102…__TEXT（最低）
// 注意：macOS 上"常量区"不是独立段，字符串字面量与代码同在 __TEXT 段。
#include <cstdio>
#include <cstdlib>
#include <cstdint>

int g_init = 42;                      // 全局已初始化 → __DATA 段
int g_zero;                           // 全局零初始化 → __BSS 段（可执行文件里不占空间）
static int g_static = 7;              // 静态生命周期，同样是全局区

int main() {
    int stack_var = 1;                                  // 栈：函数内局部变量
    const char* literal = "hello, zones";               // 常量区（macOS 在 __TEXT __cstring）
    int* heap_var = new int(2);                         // 堆：new 申请
    void* heap_malloc = std::malloc(64);                // 堆：malloc 申请

    std::printf("[代码区    ] main                 %p\n", reinterpret_cast<void*>(main));
    std::printf("[常量区    ] 字面量 \"hello, zones\"   %p\n",
                reinterpret_cast<const void*>(literal));
    std::printf("[全局区·已初始化] g_init            %p\n", reinterpret_cast<void*>(&g_init));
    std::printf("[全局区·静态      ] g_static           %p\n", reinterpret_cast<void*>(&g_static));
    std::printf("[全局区·零初始化] g_zero            %p\n", reinterpret_cast<void*>(&g_zero));
    std::printf("[堆区      ] new int               %p\n", reinterpret_cast<void*>(heap_var));
    std::printf("[堆区      ] malloc(64)            %p\n", heap_malloc);
    std::printf("[栈区      ] stack_var             %p\n", reinterpret_cast<void*>(&stack_var));

    // 断言：__DATA（全局区）地址高于 __TEXT（代码区）——段加载顺序固定，跨平台稳定
    const auto data_addr = reinterpret_cast<uintptr_t>(&g_init);
    const auto text_addr = reinterpret_cast<uintptr_t>(&main);
    if (data_addr <= text_addr) {
        std::fprintf(stderr, "断言失败：__DATA 应加载在 __TEXT 之后（地址更高）\n");
        return 1;
    }
    std::printf("断言通过：全局区(%#lx) > 代码区(%#lx)，__TEXT 在前 __DATA 在后\n",
                data_addr, text_addr);

    delete heap_var;
    std::free(heap_malloc);
    return 0;
}
