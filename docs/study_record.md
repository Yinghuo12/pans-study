## 18节课 单例模式
### 例子1
~~~cpp
class A : public pans::Singleton<A> {
    friend class pans::Singleton<A>;

public:
    void log(const std::string& msg) {
        std::cout << "[LOG]: " << msg << " data=" << m_data << std::endl;
    }

private:
    A() = default;
    ~A() = default;

    // A() {
    //     std::puts("A::A() -- only once");
    //     m_data++;
    // }
    // ~A() {
    //     std::puts("A::~A() -- only once");
    // }

private:
    int m_data{0};
};

// int main() {
//     SA::Instance().log("Hello, Meyers Singleton");
//     return 0;
// }
~~~
这段代码对应的是 **Meyers Singleton（Magic Statics，C++11+）**，标准要求函数内 `static` 局部变量初始化是线程安全；编译器会自动生成守卫 + 同步逻辑，同时做 “快路径优化”，避免每次都走重锁。

#### 1. 编译器底层生成的基础结构

编译器会偷偷插入一个**守卫标志（guard）**，一般是原子状态：未初始化 / 正在初始化 / 已初始化。
伪逻辑大致是：
~~~cpp
// 源码
A& Instance() {
    static A inst;
    return inst;
}

// 编译器展开后的逻辑
A& Instance() {
    if (guard.load(acquire) == INIT) {
        return inst; // 快路径，无锁
    }
    // 进入慢路径：拿锁，执行构造，更新守卫
    lock();
    if (guard != INIT) {
        构造 A;
        guard.store(INIT, release);
    }
    unlock();
    return inst;
}
~~~
> GCC / Clang 在 Linux 上通常用 `futex`（轻量用户态锁，不是笨重 pthread mutex）；MSVC 依赖 UCRT 的 `threadSafeInit` 实现（`/Zc:threadSafeInit`，默认打开）[Microsoft ...](https://learn.microsoft.com/zh-cn/cpp/build/reference/zc-threadsafeinit-thread-safe-local-static-initialization?f_link_type=f_linkinlinenote&flow_extra=eyJkb2NfcG9zaXRpb24iOjAsImRvY19pZCI6ImJlOGZmNjBlYTJiNjkwMzEtZGU0YzFiYTRlZTFkOWYxNCIsImlubGluZV9kaXNwbGF5X3Bvc2l0aW9uIjowfQ%3D%3D&view=msvc-170)

#### 2. 几项 “加锁相关” 的优化

1. **一次初始化完成之后，后续调用走无锁快路径**
只要守卫标记已经是 “初始化完成”，之后每一次 `Instance()` 只做一次原子 load，不再加锁、不再阻塞。这是最重要的优化，单例拿到之后反复调用几乎没有同步开销。
2. **轻量级锁，而不是重型互斥量**
不是直接上 `std::mutex`。Linux 的 `futex`：无竞争时几乎没有内核开销；只有多线程刚好抢初始化的时候才进入内核阻塞。
3. **常量初始化的提前评估（能静态搞定就不动态锁）**
如果这个 `static` 变量可以在编译期常量初始化（constexpr 构造），编译器可以直接放到静态存储区，**完全不生成运行时锁和守卫**，main 前就完成，没有同步开销。

#### 3. 与注释中的代码对比
~~~cpp
A() = default;
~~~
这是**显式默认构造函数**。

- 由编译器生成构造逻辑：只做成员的默认初始化。你的 `int m_data{0};` 已经有类内初始化器，会被初始化为 0。
- 函数体是空的，没有自定义代码（没有 `puts`、没有 `m_data++`）。
- 如果满足条件，它可以是 `constexpr`、可以被编译器做很多优化，甚至在编译期完成初始化（常量初始化），**有可能完全不进运行时构造流程、不触发 futex 慢路径**（要看是不是满足常量初始化条件）。
- 它仍然是一个合法构造函数，Meyers 单例的静态初始化守卫逻辑依然照常存在（除非被常量初始化优化掉）。

~~~cpp
A() {
    std::puts("A::A() -- only once");
    m_data++;
}
~~~
这是**用户提供的自定义构造函数**：

- 里面有函数调用 `puts` + 自增逻辑，属于有副作用的动态代码。
- 不再是简单默认构造，一般**不能走编译期常量初始化**，运行时一定会执行这段代码。
- 触发 Meyers 静态局部变量的动态初始化流程：第一次调用 `Instance()` 走到慢路径、走守卫 + 同步（futex / 平台初始化锁），然后执行你写的这几行。
- `m_data` 会先类内初始化为 0，然后构造里再 `++`，最终变成 1。

只要构造里面存在**无法在编译期完成、带有运行时副作用**的操作，就不能做常量初始化，只能等到运行时才执行构造。

#### 4. 总结
**区分两种静态初始化:**
- **常量初始化（static constant initialization）**：编译期 / 加载期完成。对象的值在程序跑 `main` 之前就已经固定在内存里，不需要跑构造函数指令，不需要 Meyers 的那个初始化守卫、futex 锁。前提：构造是 `constexpr`、所有初始化都无运行时副作用。
- **动态初始化（dynamic initialization）**：必须在运行时执行构造函数代码。
Meyers 单例的 `static A inst;` 属于函数内静态变量：它是**懒初始化**，不是 `main` 启动前就跑，而是**第一次走到这个函数的时候才触发动态初始化流程**。

**对比两种代码:**
- 分支 A（常量初始化）`static T inst;` 的值在编译 / 链接阶段就确定，程序加载到内存时，这块内存已经是完成好的对象。
此时不需要 “第一次调用时再初始化”，守卫标记直接预置为「已初始化」。
优化狠一点的编译器甚至直接删掉守卫和慢路径，`Instance()` 就简单返回地址，完全没有锁逻辑。
- 分支 B（动态初始化）
不能常量初始化（比如构造里有 `puts`），就保留完整守卫：原子状态判断、慢路径、futex 同步，汇编里能看到对应的同步代码。

### 例子2
~~~cpp
// singleton.hpp 继承式模板
template <typename T>
class Singleton {
public:
    static T& Instance() {
        static T instance;
        return instance;
    }

public:
    Singleton(const Singleton&) = delete;
    Singleton(Singleton&&) = delete;
    Singleton& operator=(const Singleton&) = delete;
    Singleton& operator=(Singleton&&) = delete;

protected:
    Singleton() = default;
    ~Singleton() = default;
};
~~~

用途：业务类 `class A : public Singleton<A>`。
- `protected` 构造、析构：子类 `A` 继承时，可以调用基类默认构造；外部不能直接构造 `Singleton<T>`。合理。
- 注意：这个方案要求业务类继承它；A 的构造要管好，不然别人还能构造 A。

~~~cpp
// test_singleton.cpp 版本1 独立 Meyers 单例
class Singleton {
public:
    static Singleton& Instance() {
        static Singleton instance;
        return instance;
    }

public:
    Singleton(const Singleton&) = delete;
    Singleton(Singleton&&) = delete;
    Singleton& operator=(const Singleton&) = delete;
    Singleton& operator=(Singleton&&) = delete;

private:
    Singleton() = default;
    ~Singleton() = default;
};
~~~

- `private` 构造析构：只有类内部的 `Instance()` 可以构造 static 实例，外部不能造对象，这是核心约束。

~~~cpp
// test_singleton.cpp 版本2 包装模板 + 友元
template<typename T>
class Singleton {
public:
    static inline T& Instance() {
        static T instance;
        return instance;
    }

public:
    Singleton(const Singleton&) = delete;
    Singleton(Singleton&&) = delete;
    Singleton& operator=(const Singleton&) = delete;
    Singleton& operator=(Singleton&&) = delete;

private:
    Singleton() = delete;
    // ~Singleton() = delete;
};

class A {
public:
    A(const A&) = delete;
    A(A&&) = delete;
    A& operator=(const A&) = delete;
    A& operator=(A&&) = delete;

private:
    A() = default;
    ~A() = default;

    friend class Singleton<A>;
};
~~~

- `Singleton<T>` 只是一个工具包装，我们永远不打算创建 `Singleton<A>` 对象，所以构造直接 `delete`，全部放 `private`。
- `A` 的构造私有，友元给 `Singleton<A>`，于是只有 `Instance()` 里面的 `static T instance` 可以构造 A；外部不能构造 A。
- 不需要析构函数，构造函数删除了，意味着无法构造出 `Singleton<T>` 实例，也就不存在析构这个对象的机会，析构函数是否删除基本不影响；

## 19节课 CMake管理第三方库
~~~bash
# yaml-cpp
git submodule add -b master https://github.com/jbeder/yaml-cpp.git third_party/yaml-cpp

# abseil-cpp
git submodule add -b master https://github.com/abseil/abseil-cpp.git third_party/abseil-cpp

# protobuf
git submodule add -b main https://github.com/protocolbuffers/protobuf.git third_party/protobuf

# rapidjson
git submodule add -b master https://github.com/Tencent/rapidjson.git third_party/rapidjson

# tinyxml2
git submodule add -b master https://github.com/leethomason/tinyxml2.git third_party/tinyxml2

# kcp
git submodule add -b master https://github.com/skywind3000/kcp.git third_party/kcp

# zlib
git submodule add -b master https://github.com/madler/zlib.git third_party/zlib
~~~
## 23节课 获取运行时函数调用堆栈
~~~bash
## 测试
cmake .. -DCMAKE_BUILD_TYPE=Debug          # 标准 assert 生效，断言命中直接 abort
cmake .. -DCMAKE_BUILD_TYPE=Release        # NDEBUG，标准 assert 被关闭，走软断言控制流继续跑
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo # NDEBUG、带调试符号，关闭标准 assert，适合线上环境拿到栈并解析行号
~~~

## 27节课 配置模块-常见类型与YAML Node相互转换
~~~cpp
// convert.h

// 模板偏特化
emplate <typename T, typename A>
class ConfigConvert<std::vector<T, A>> : public detail::SequenceConvert<std::vector<T, A>> {};

template <typename T, typename A>
class ConfigConvert<std::list<T, A>> : public detail::SequenceConvert<std::list<T, A>> {};

template <typename T, typename C, typename A>
class ConfigConvert<std::set<T, C, A>> : public detail::SequenceConvert<std::set<T, C, A>> {};

template <typename T, typename H, typename E, typename A>
class ConfigConvert<std::unordered_set<T, H, E, A>> : public detail::SequenceConvert<std::unordered_set<T, H, E, A>> {};

template <typename T, typename C, typename A>
class ConfigConvert<std::map<std::string, T, C, A>> : public detail::StringMapConvert<std::map<std::string, T, C, A>> {};

template <typename T, typename H, typename E, typename A>
class ConfigConvert<std::unordered_map<std::string, T, H, E, A>> : public detail::StringMapConvert<std::unordered_map<std::string, T, H, E, A>> {};
~~~

- `vector<T, A>`：`T` 元素，`A` 分配器
- `list<T, A>`：`T` 元素，`A` 分配器
- `set<T, C, A>`：`T` 元素，`C` 比较器，`A` 分配器
- `unordered_set<T, H, E, A>`：`T` 元素，`H` 哈希，`E` 判等，`A` 分配器
- `map<std::string, T, C, A>`：Key 固定 `std::string`，`T` 是值，`C` 比较器，`A` 分配器
- `unordered_map<std::string, T, H, E, A>`：Key 固定 `std::string`，`T` 是值，`H` 哈希，`E` 判等，`A` 分配器。



~~~cpp
// 标准容器的标准模板签名

// vector
template<class T, class Allocator = std::allocator<T>>
class vector;

// list
template<class T, class Allocator = std::allocator<T>>
class list;

// set
template<class T, class Compare = std::less<T>, class Allocator = std::allocator<T>>
class set;

// unordered_set
template<
    class T,
    class Hash = std::hash<T>,
    class KeyEqual = std::equal_to<T>,
    class Allocator = std::allocator<T>
>
class unordered_set;

// map
template<
    class Key,
    class T,
    class Compare = std::less<Key>,
    class Allocator = std::allocator<std::pair<const Key, T>>
>
class map;

// unordered_map
template<
    class Key,
    class T,
    class Hash = std::hash<Key>,
    class KeyEqual = std::equal_to<Key>,
    class Allocator = std::allocator<std::pair<const Key, T>>
>
class unordered_map;
~~~

## 34节课 科学接入boost协程库
官网：https://www.boost.org/
~~~bash
# 1. 下载
wget https://archives.boost.io/release/1.92.0/source/boost_1_92_0.tar.gz

# 2. 解压
tar -zxvf boost_1_92_0.tar.gz

# 3. 配置
cd boost_1_92_0
./bootstrap.sh

# 4. 编译bcp
./b2 tools/bcp

# 5. 添加到third_party
cd /home/yinghuo/code/proj/pans/third_party
mkdir boost_1_92_0

cd /home/yinghuo/code/proj/pans/boost_1_92_0

dist/bin/bcp \
--boost=/home/yinghuo/code/proj/pans/boost_1_92_0 \
boost/context/fiber.hpp \
boost/context/detail/exception.hpp \
boost/context/fixedsize_stack.hpp \
boost/context/protected_fixedsize_stack.hpp \
boost/context/stack_traits.hpp \
/home/yinghuo/code/proj/pans/third_party/boost_1_92_0

cp LICENSE_1_0.txt /home/yinghuo/code/proj/pans/third_party/boost_1_92_0
~~~

## 57节课 系统函数hook
~~~cpp
#define HOOK_FUN(XX) \
    XX(sleep)       \
    XX(usleep)      \
    XX(nanosleep)   \
    XX(socket)      \
    XX(socketpair)  \
    XX(connect)     \
    XX(accept)      \
    XX(read)        \
    XX(readv)       \
    XX(recv)        \
    XX(recvfrom)    \
    XX(recvmsg)     \
    XX(recvmmsg)    \
    XX(write)       \
    XX(writev)      \
    XX(send)        \
    XX(sendto)      \
    XX(sendmsg)     \
    XX(close)       \
    XX(fcntl)       \
    XX(ioctl)       \
    XX(getsockopt)  \
    XX(setsockopt)
// ......

__attribute__((constructor(101))) void hook_init() noexcept {
    static std::once_flag once;
    try {
        std::call_once(once, []() {
#define XX(name) \
            name ## _f = reinterpret_cast<name ## _fun>(dlsym(RTLD_NEXT, #name)); \
            if(name ## _f == nullptr) std::abort();
            HOOK_FUN(XX)
#undef XX
        });
    } catch(...) {
        std::abort();
    }
}
~~~
1. `__attribute__((constructor(101)))` 是 `GCC` 和 `Clang` 编译器提供的程序启动初始化机制。此段表示编译器会把 `hook_init` 函数的地址注册到 `.init_array` 的代码段中，在main函数之前执行，并且优先级为101(数字越小优先级越高)。

2. `std::call_once` 是 `C++11` 提供的线程安全机制，保证 `once` 只执行一次，防止多线程同时执行 `hook_init` 函数。

以上函数展开如下：
~~~cpp
__attribute__((constructor(101))) void hook_init() noexcept {
    static std::once_flag once;
    try {
        std::call_once(once, []() {
            sleep_f = reinterpret_cast<sleep_fun>(dlsym(RTLD_NEXT, "sleep"));
            if(sleep_f == nullptr) std::abort();
            usleep_f = reinterpret_cast<usleep_fun>(dlsym(RTLD_NEXT, "usleep"));
            if(usleep_f == nullptr) std::abort();
            nanosleep_f = reinterpret_cast<nanosleep_fun>(dlsym(RTLD_NEXT, "nanosleep"));
            if(nanosleep_f == nullptr) std::abort();
            socket_f = reinterpret_cast<socket_fun>(dlsym(RTLD_NEXT, "socket"));
            if(socket_f == nullptr) std::abort();...
        });
    } catch(...) {
        std::abort();
    }
}
~~~
- `__attribute__((constructor))` 是什么？

    这是 GCC/Clang 编译器扩展，不是标准 C/C++ 语法。它告诉编译器：“生成初始化代码，在 `main()` 之前自动调用这个函数”。

- `__attribute__((constructor(101)))` 里的 101 是什么？

    这是构造函数优先级的保留范围约定。GCC/Clang 的优先级划分如下：
    0~100：保留给编译器和系统库使用：动态连接器、C/C++ 运行库、其它编译器基础设施

    101~65535：用户代码的安全区间。

    如果没有指定，默认优先级是 65535，编译器随机排。

- `dlsym`是什么? 

    从接下来的elf模块中查找符号，并返回其地址。`RTLD_NEXT` 表示查找下一个模块，即系统库的符号（linux中可执行文件的格式是elf，一个进程可以有多个elf模块，比如说一个so动态库就是一个独立的elf模块，而一个可执行文件也是一个elf模块。`dlsym` 函数用来跳过当前模块，查找下一个模块的符号）。后面通过`reinterpret_cast` 转换为函数指针类型并赋值给自定义函数指针变量。
