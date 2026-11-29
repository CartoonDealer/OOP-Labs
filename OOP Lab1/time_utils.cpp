#include "time_utils.h"
#include <ctime>

Date TimeUtils::get_today() {
    std::time_t t = std::time(nullptr);
    std::tm now_tm;

#ifdef _WIN32
    localtime_s(&now_tm, &t);
#else
    localtime_r(&t, &now_tm);
#endif

    return Date(now_tm.tm_mday, now_tm.tm_mon + 1, now_tm.tm_year + 1900);
}