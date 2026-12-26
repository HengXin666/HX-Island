// Memory figures of this process from /proc/self/status, for --report-memory
#pragma once

#include <QString>

namespace island {

// "VmRSS 41234 kB, RssAnon 20480 kB, RssFile 20000 kB, RssShmem 754 kB, VmHWM ..." or "" off Linux
QString memoryReport();

} // namespace island
