#pragma once
/*
 * noncopyable被继承之后，派生对象可以正常的构造和析构，
 * 但是禁止拷贝构造，和赋值
 * 如果给每一个类都写一个 = delete会很累，所以通过基类继承
 */
class noncopyable{
public:
    noncopyable(const noncopyable &) = delete;
    noncopyable& operator=(const noncopyable&) = delete;
protected:
    noncopyable() = default;
    ~noncopyable() = default;
};