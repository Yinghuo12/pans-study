#ifndef PANS_INCLUDE_PANS_SINGLETON_HPP
#define PANS_INCLUDE_PANS_SINGLETON_HPP

namespace pans {

// CRTP Meyers Singleton。
//
// 用法：
//   class A : public pans::Singleton<A> {
//       friend class pans::Singleton<A>;   // 必须：让 Instance() 能构造/析构 A
//   private:
//       A() = default;
//       ~A() = default;
//   };

template <typename T>
class Singleton {
public:
    static T& Instance() {
        static T instance;
        return instance;
    }

public:
    Singleton(const Singleton&) = delete;
    Singleton& operator=(const Singleton&) = delete;
    Singleton(Singleton&&) = delete;
    Singleton& operator=(Singleton&&) = delete;

protected:
    Singleton() = default;
    ~Singleton() = default;
};

}

#endif // PANS_INCLUDE_PANS_SINGLETON_HPP