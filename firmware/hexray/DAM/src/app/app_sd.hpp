#pragma once

#include <expected>
#include "io_filesystem.hpp"
#include "util_errorCodes.hpp"

namespace app::sd
{
/**
 * Initialise the filesystem, open the boot log, and upgrade the SD bus. Intended to run once from
 * TaskLogging at startup.
 */
void initLogFs();

/**
 * Initialise the filesystem object and log the file descriptor for the file.
 * @return FileSystemError status if failure
 */
std::expected<void, io::FileSystem::FileSystemError> init_fs();

/**
 * Request a metadata rewrite / log sync from another task. The work is deferred to
 * service(), which runs on TaskLogging (the sole SD owner), so callers never touch the SD driver.
 */
void requestMetadataUpdate();
void requestSync();

/**
 * Run any pending requests. Must only be called from TaskLogging.
 */
void service();

/**
 * Returns the open log file descriptor.
 */
uint32_t getLogFd();

/**
 * Returns the current boot hash.
 */
uint32_t getBootHash();

/**
 * Returns the current boot count.
 */
uint32_t getBootCount();

/**
 * Returns true if the log file is currently open.
 */
bool isLogOpen();
} // namespace app::sd
