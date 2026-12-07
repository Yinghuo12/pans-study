#ifndef PANS_INCLUDE_PANS_MACROS_H
#define PANS_INCLUDE_PANS_MACROS_H

#include <cassert>

#include <pans/logger/log.h>
#include <pans/utils/system_utils.h>

#define PANS_ASSERT(condition) \
    if (!(condition)) [[unlikely]] { \
        PANS_LOG_FATAL(PANS_LOG_ROOT()) << "Assert failed: " << #condition << "\nStacktrace:\n" << pans::GetBacktrace(); \
        assert(condition); \
    }

#define PANS_ASSERT2(condition, message) \
    if (!(condition)) [[unlikely]] { \
        PANS_LOG_FATAL(PANS_LOG_ROOT()) << "Assert " << #condition << " failed. [" << message << "].\nStacktrace:\n" << pans::GetBacktrace(); \
        assert(condition); \
    }

#define ASSERT_RETVAL(condition, retval) \
    do { \
        if (condition) [[likely]] break; \
        PANS_ASSERT(condition) \
        return retval; \
    } while (false)

#define ASSERT_RETVAL2(condition, retval, message) \
    do { \
        if (condition) [[likely]] break; \
        PANS_ASSERT2(condition, message) \
        return retval; \
    } while (false)

#define ASSERT_RETNONE(condition) \
    do { \
        if (condition) [[likely]] break; \
        PANS_ASSERT(condition) \
        return; \
    } while (false)

#define ASSERT_RETNONE2(condition, message) \
    do { \
        if (condition) [[likely]] break; \
        PANS_ASSERT2(condition, message) \
        return; \
    } while (false)

#define ASSERT_NOEFFECT(condition) \
    do { \
        if (condition) [[likely]] break; \
        PANS_ASSERT(condition) \
    } while (false)

#define ASSERT_NOEFFECT2(condition, message) \
    do { \
        if (condition) [[likely]] break; \
        PANS_ASSERT2(condition, message) \
    } while (false)

#define ASSERT_CONTINUE(condition) \
    if (!(condition)) [[unlikely]] { \
        PANS_ASSERT(condition) \
        continue; \
    } else { }

#define ASSERT_CONTINUE2(condition, message) \
    if (!(condition)) [[unlikely]] { \
        PANS_ASSERT2(condition, message) \
        continue; \
    } else { }

#define ASSERT_BREAK(condition) \
    if (!(condition)) [[unlikely]] { \
        PANS_ASSERT(condition) \
        break; \
    } else { }

#define ASSERT_BREAK2(condition, message) \
    if (!(condition)) [[unlikely]] { \
        PANS_ASSERT2(condition, message) \
        break; \
    } else { }

#endif // PANS_INCLUDE_PANS_MACROS_H_

