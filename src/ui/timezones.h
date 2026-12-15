#pragma once

// POSIX time zone rules, including summer time.
namespace ui {

struct TimeZone {
  const char* name;
  const char* rule;
};

constexpr TimeZone TIMEZONES[] = {
    {"UTC", "UTC0"},
    {"London, Dublin", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Paris, Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Athens, Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Moscow, Istanbul", "<+03>-3"},
    {"Dubai", "<+04>-4"},
    {"India", "IST-5:30"},
    {"Bangkok", "<+07>-7"},
    {"China, Singapore", "CST-8"},
    {"Tokyo, Seoul", "JST-9"},
    {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"Sao Paulo", "<-03>3"},
    {"New York", "EST5EDT,M3.2.0,M11.1.0"},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
};
constexpr int TIMEZONE_COUNT = sizeof(TIMEZONES) / sizeof(TIMEZONES[0]);

}  // namespace ui
