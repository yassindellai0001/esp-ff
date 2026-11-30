#pragma once
#include <string>
#include <mutex>
#include <fstream>

namespace logger {

enum class Level {
    Info,
    Warn,
    Error,
    Debug,
};

// Initialize the logger. Logs are written to appdata/esp_ff/esp.log.
bool init(Level minLevel = Level::Info);

// Write a log line. Thread-safe.
void log(Level level, const std::string& message);

// Convenience macros
#define LOG_INFO(msg)  logger::log(logger::Level::Info,  msg)
#define LOG_WARN(msg)  logger::log(logger::Level::Warn,  msg)
#define LOG_ERROR(msg) logger::log(logger::Level::Error, msg)
#define LOG_DEBUG(msg) logger::log(logger::Level::Debug, msg)

} // namespace logger
