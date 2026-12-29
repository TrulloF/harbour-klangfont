#ifndef FILECACHE_H
#define FILECACHE_H

#include <QStringList>

#include <atomic>

// Reads files into the system's file cache. The samples of an instrument are
// scattered over a SoundFont, and reading them from a memory card takes many
// seconds; from the cache it takes a fraction of a second.
namespace FileCache
{
// Does nothing if the files would take more than half of the available memory.
// Waits while pause is set and returns early on abort.
void warmUp(const QStringList &files, const std::atomic<bool> &pause, const std::atomic<bool> &abort);
}

#endif // FILECACHE_H
