#pragma once
#include <cstddef>
#include "cmsis_os2.h"
#include "FreeRTOS.h"
#include <string_view>
#include "hw_mpu.hpp"

namespace hw::rtos
{
class StaticTask
{
  public:
    template <size_t SizeWords> struct StaticTaskStack
    {
        static_assert(SizeWords % 2 == 0, "Stack size must be a multiple of 8 bytes (2 words) for proper alignment.");
        alignas(32) volatile uint32_t guard[8]       = {}; // MPU requires 32-byte aligned addresses
        alignas(8) volatile uint32_t data[SizeWords] = {};
    };

  private:
    struct StaticTaskStackRef
    {
        uint32_t    *data;
        uint32_t    *guard;
        const size_t size;
        // ReSharper disable once CppNonExplicitConvertingConstructor
        template <size_t T>
        constexpr StaticTaskStackRef(StaticTaskStack<T> &s)
          : data(const_cast<uint32_t *>(s.data)), guard(const_cast<uint32_t *>(s.guard)), size(T)
        {
            // Guard must sit at a lower address than data so stack overflows into the guard
            static_assert(offsetof(StaticTaskStack<T>, data) == sizeof(StaticTaskStack<T>::guard));
        }
        StaticTaskStackRef() = delete;
    };

  public:
    constexpr explicit StaticTask(
        const osPriority_t       priority,
        const std::string_view   name,
        const osThreadFunc_t     func,
        const StaticTaskStackRef stack)
      : prio_(priority), name_(name), fn_(func), stack_(stack)
    {
        // Runtime osThreadAttr_t assignments
        attr_.name       = name_.data();
        attr_.cb_mem     = &cb_;
        attr_.cb_size    = sizeof(cb_);
        attr_.stack_mem  = stack_.data;
        attr_.stack_size = stack.size * sizeof(uint32_t);
        attr_.priority   = prio_;
    }

    constexpr explicit StaticTask(
        const osPriority_t       priority,
        void                    *argument,
        const std::string_view   name,
        const osThreadFunc_t     func,
        const StaticTaskStackRef stack)
      : prio_(priority), name_(name), fn_(func), argument_(argument), stack_(stack)
    {
        // Runtime osThreadAttr_t assignments
        attr_.name       = name_.data();
        attr_.cb_mem     = &cb_;
        attr_.cb_size    = sizeof(cb_);
        attr_.stack_mem  = stack_.data;
        attr_.stack_size = stack.size * sizeof(uint32_t);
        attr_.priority   = prio_;
    }

    void start() const
    {
#if defined(STM32H733xx) && !defined(IS_BOOTLOADER)
        // H7 has no stack limit registers so each task has an MPU guard region
        // The bootloader does not enable the MPU so it has no guards
        hw::mpu::addStackGuard(stack_.guard);
#endif
        id_ = osThreadNew(fn_, argument_, &attr_);
    }
    osThreadId_t id() const { return id_; }
    size_t       stackSize() const { return stack_.size; }

  private:
    const osPriority_t       prio_;
    const std::string_view   name_;
    osThreadFunc_t           fn_;
    mutable osThreadId_t     id_{};
    StaticTask_t             cb_{};
    void                    *argument_{};
    osThreadAttr_t           attr_{};
    const StaticTaskStackRef stack_;
};
} // namespace  hw::rtos