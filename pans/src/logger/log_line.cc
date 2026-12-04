#include <array>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <new>
#include <ostream>
#include <vector>

#include <pans/logger/log.h>
#include <pans/utils/system_utils.h>
#include <pans/utils/thread_utils.h>

#include "logger/buffer.h"
#include "logger/buffer_config.h"
#include "logger/logger_impl.h"
#include "logger/log_record.h"

namespace pans::detail {

struct LogLine::Impl final{
    Impl(Logger& logger, LogLevel::Level level, u32 line, std::string_view file_name)
        : m_logger(logger)
        , m_level(level)
        , m_line(line)
        , m_fileName(file_name)
        , m_timestamp(std::chrono::system_clock::now())
        , m_elapsed(GetElapsedTime())
        , m_threadId(GetThreadId())
        , m_fiberId(GetFiberId())
        , m_threadName(GetThreadName())
        , m_streamBuffer(m_inlineBuffer)
        , m_stream(&m_streamBuffer) {

    }

    [[nodiscard]] LogRecordView getRecord() const noexcept {
        return {
            m_level,                // 日志级别
            m_logger.getName(),     // 日志记录器名称
            m_inlineBuffer.view(),  // 日志消息
            m_timestamp,            // 日志时间戳
            m_elapsed,              // 日志时间间隔
            m_threadId,             // 线程ID
            m_fiberId,              // 协程ID
            m_threadName,           // 线程名
            m_fileName,             // 日志文件名
            m_line,                 // 日志行号
        };
    }

    Logger& m_logger;                   // 日志记录器
    LogLevel::Level m_level;            // 日志级别
    u32 m_line = 0;                     // 日志行号
    std::string_view m_fileName;        // 日志文件名
    std::chrono::system_clock::time_point m_timestamp;  // 日志时间戳
    std::chrono::steady_clock::duration m_elapsed;      // 日志时间间隔
    u64 m_threadId = 0;                 // 线程ID
    u64 m_fiberId = 0;                  // 协程ID
    std::string_view m_threadName;      // 线程名
    InlineBuffer<LOG_MESSAGE_INLINE_CAPACITY> m_inlineBuffer;       // 日志消息缓冲区
    SmallStreamBuffer<LOG_MESSAGE_INLINE_CAPACITY> m_streamBuffer;  // 日志消息流缓冲区
    std::ostream m_stream;              // 日志消息流
};

LogLine::LogLine(Logger& logger, LogLevel::Level level, u32 line, std::string_view file_name) {
    static_assert(sizeof(Impl) <= LOG_LINE_IMPL_SIZE, "LogLine inline implementation storage is too small");
    static_assert(alignof(Impl) <= alignof(std::max_align_t), "LogLine implementation requires excessive alignment");
    std::construct_at(reinterpret_cast<Impl*>(m_implStorage), logger, level, line, file_name);  // placement new
}

LogLine::Impl& LogLine::getImpl() noexcept {
    return *std::launder(reinterpret_cast<Impl*>(m_implStorage));
}

LogLine::~LogLine() noexcept {
    Impl& impl = getImpl();
    LoggerAccess::Submit(impl.m_logger, impl.getRecord());
    std::destroy_at(&impl);
}

std::ostream& LogLine::stream() noexcept {
    return getImpl().m_stream;
}

void LogPrintf(Logger& logger, LogLevel::Level level, u32 line, std::string_view file_name, const char* format, ...) {
    LogLine log_line(logger, level, line, file_name);
    if(format == nullptr) {
        log_line.stream() << "<null-format>";
        return;
    }

    std::array<char, PRINTF_FORMAT_INLINE_CAPACITY> inline_buffer;

    va_list arguments;
    va_list arguments_copy; // 访问可变参数会破坏参数指针偏移量，为了能再次访问可变参数包，必须拷贝一份
    va_start(arguments, format);
    va_copy(arguments_copy, arguments);
    const int required_size = std::vsnprintf(inline_buffer.data(), inline_buffer.size(), format, arguments);
    va_end(arguments);

    if(required_size < 0) {
        va_end(arguments_copy);
        log_line.stream() << "<format-error>";
        return;
    }
    
    const std::size_t message_size = static_cast<std::size_t>(required_size);
    if(message_size < inline_buffer.size()) {
        va_end(arguments_copy);
        log_line.stream().write(inline_buffer.data(), static_cast<std::streamsize>(message_size));
        return;
    }
    
    std::vector<char> overflow_buffer(message_size + 1);
    const int second_result = std::vsnprintf(overflow_buffer.data(), overflow_buffer.size(), format, arguments_copy);
    va_end(arguments_copy);
    if(second_result < 0) {
        log_line.stream() << "<format-error>";
        return;
    }
    
    log_line.stream().write(overflow_buffer.data(), static_cast<std::streamsize>(message_size));
    // 到这里还只是在内存里格式化这条日志, 出了这个函数，log_line对象析构，才把日志从内存提交到logger的appender中去
}

} // namespace pans::detail