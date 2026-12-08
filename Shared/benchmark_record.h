#pragma once
#include "benchmark.h"
#define VT_BENCH_PATH "ur0:data/VitaTuner/benchmark.bin"
typedef struct {
 VtBenchResult result;
 char id[12];
 uint32_t ram_peak, vram_peak, cpu_min,cpu_max,gpu_min,gpu_max;
 int32_t battery_start,battery_end;
} VtBenchRecord;
