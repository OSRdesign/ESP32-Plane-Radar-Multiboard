#pragma once

// One aircraft, fixed size so the list never fragments the heap.
struct Aircraft {
  char hex[8];
  char flight[9];
  double lat, lon;
  int altitudeFt;   // 0 when on the ground or unknown
  float speedKt;
  float trackDeg;
  float seenPosSec; // age of the position
  int climbFpm;
  char squawk[5];
  char reg[10];     // registration and type, when the receiver has its database loaded
  char type[5];
};
