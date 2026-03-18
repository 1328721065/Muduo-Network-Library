#include "Timestamp.h"
#include <time.h>
#include <chrono>
Timestamp::Timestamp() : microSecondsSinceEpoch_(0) {}

Timestamp::Timestamp(int64_t microSecondsSinceEpoch) : microSecondsSinceEpoch_(microSecondsSinceEpoch) {}

Timestamp Timestamp::now()
{
    auto now = std::chrono::system_clock::now();
    auto mincroSeconds = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
    return Timestamp(mincroSeconds);
}

std::string Timestamp::toString() const
{
    char buf[128] = {0};
    time_t seconds = static_cast<time_t>(microSecondsSinceEpoch_ / 100000);
    int microseconds = static_cast<time_t>(microSecondsSinceEpoch_ % 1000000);
    struct tm tm_time;
    localtime_r(&seconds, &tm_time);
    snprintf(buf, 128, "%4d/%02d/%02d %02d:%02d:%02d.%06d",
             tm_time.tm_year + 1900,
             tm_time.tm_mon + 1,
             tm_time.tm_mday,
             tm_time.tm_hour,
             tm_time.tm_min,
             tm_time.tm_sec,
             microseconds);
    return buf;
}

// #include <iostream>
// int main(int argc, char const *argv[])
// {
//     std::cout << Timestamp::now().toString() << std::endl;
//     return 0;
// }
