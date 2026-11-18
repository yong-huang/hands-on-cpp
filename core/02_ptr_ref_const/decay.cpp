// decay.cpp —— 数组名不是指针：表达式里退化（decay），decltype 里不退化
// "数组名退化"规则：int[5] 在表达式中退化为 int*（指向首元素）；sizeof、&、decltype 例外
#include <cstdio>
#include <type_traits>

void takes(int p[5]);  // 写的是数组形参，签名早已退化成 void(int*)

int a[5];  // 全局数组，便于 decltype 取类型

static_assert(std::is_array_v<int[5]>,              "int[5] 是数组类型");
static_assert(!std::is_pointer_v<int[5]>,           "数组不是指针");
static_assert(std::is_same_v<decltype(a), int[5]>,  "decltype(a) 不退化：仍是 int[5]");
static_assert(std::is_same_v<decltype(a + 0), int*>, "参与运算即退化：int*");
static_assert(std::is_same_v<decltype(+a), int*>,   "一元 + 也触发退化");
static_assert(std::is_same_v<decltype(&a), int(*)[5]>, "&a 是「指向整个数组」的指针，不退化");
static_assert(std::is_same_v<decltype(takes), void(int*)>, "形参 int p[5] 在签名里已是 int*");

int main() {
    std::printf("sizeof(a)=%zu  sizeof(int*)=%zu  （退化前后尺寸：20 → 8）\n",
                sizeof(a), sizeof(int*));
    std::printf("a=%p  &a[0]=%p  &a=%p\n", (void*)a, (void*)&a[0], (void*)&a);
    std::printf("三者数值相同、类型不同：a/首元素地址是 int*，&a 是 int(*)[5]\n");
    return 0;  // 本文件能编译 = 上面 7 条 static_assert 全部成立
}
