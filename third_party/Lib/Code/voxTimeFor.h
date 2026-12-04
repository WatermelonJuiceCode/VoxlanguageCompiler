#ifndef VOX_TIME_FOR_H
#define VOX_TIME_FOR_H

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <ctime>

#include "vox_runtime.h"

inline int64_t vox_time_now() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
inline int64_t vox_time_now_sec() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

inline std::tm toTm(int64_t ts) {
    std::time_t t = static_cast<std::time_t>(ts / 1000);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}

inline int vox_time_year(int64_t ts)   { return toTm(ts).tm_year + 1900; }
inline int vox_time_month(int64_t ts)  { return toTm(ts).tm_mon  + 1;    }
inline int vox_time_day(int64_t ts)    { return toTm(ts).tm_mday;        }
inline int vox_time_hour(int64_t ts)   { return toTm(ts).tm_hour;        }
inline int vox_time_minute(int64_t ts) { return toTm(ts).tm_min;         }
inline int vox_time_second(int64_t ts) { return toTm(ts).tm_sec;         }

inline vox::String vox_time_format(int64_t ts, vox::String pattern) {
    std::tm tm = toTm(ts);
    char buf[128];
    std::strftime(buf, sizeof(buf), pattern.raw().c_str(), &tm);
    return vox::String(buf);
}

inline void vox_time_sleep(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}


#endif