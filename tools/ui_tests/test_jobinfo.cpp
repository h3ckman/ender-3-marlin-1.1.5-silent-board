// Streams a Cura file through JobInfo like the firmware's SD reader does.
#include "feature/job_info.h"
#include "module/printcounter.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
FakeTimer print_job_timer;

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: test FILE.gcode [slowdown]\n"); return 2; }
  const double slow = argc > 2 ? atof(argv[2]) : 1.9, heatup = 180;   // Simulated reality
  FILE *f = fopen(argv[1], "r");
  if (!f) { perror(argv[1]); return 2; }
  const char *base = strrchr(argv[1], '/'); base = base ? base + 1 : argv[1];
  JobInfo::set_name(base);
  JobInfo::reset();
  printf("name shown: \"%s\"\n", JobInfo::name);
  char line[512]; double cura_now = 0; unsigned shown = 0, worst = 0;
  while (fgets(line, sizeof line, f)) {
    if (line[0] != ';') continue;
    // The firmware keeps at most 23 characters after the ';'
    char c[24]; size_t n = 0;
    for (const char *p = line + 1; *p && *p != '\n' && *p != '\r' && n < sizeof c - 1; ++p) c[n++] = *p;
    c[n] = 0;
    if (!strncmp(c, "TIME_ELAPSED:", 13)) cura_now = atof(c + 13);
    // Reality: heating, then everything takes `slow` times Cura's estimate
    print_job_timer.now = uint32_t(heatup + cura_now * slow);
    const uint16_t before = JobInfo::layer;
    JobInfo::comment(c);
    if (JobInfo::layer != before || !strncmp(c, "TIME_ELAPSED:", 13)) {
      if (strncmp(c, "TIME_ELAPSED:", 13)) continue;              // Report once per layer, at its end
      const int32_t left = JobInfo::remaining();
      const double truth = (JobInfo::cura_total - cura_now) * slow;
      const unsigned err = unsigned(left >= 0 ? abs(int(left - truth)) : 0);
      if (JobInfo::cura_elapsed >= 60 && err > worst) worst = err;
      if (shown++ < 6 || JobInfo::layer == JobInfo::layer_count)
        printf("layer %3u/%u  cura %6.0fs  real %6us  left %6ds  truth %6.0fs  err %us\n",
               JobInfo::layer, JobInfo::layer_count, cura_now, print_job_timer.now, left, truth, err);
    }
  }
  fclose(f);
  printf("header: cura_total %us  filament %u.%02u m  layers %u  layer height %s mm  size %ux%ux%u mm\n",
         JobInfo::cura_total, JobInfo::filament_cm / 100, JobInfo::filament_cm % 100, JobInfo::layer_count,
         JobInfo::layer_h, JobInfo::size_x, JobInfo::size_y, JobInfo::size_z);
  // The confirm screen's "real ~" estimate learns from a finished print
  JobInfo::finish(true);
  printf("after finish: last_ratio %u%% (real/Cura, includes heating)\n", JobInfo::last_ratio_pct);
  // Live Z on layer 1: babystep count -> microns shown on the footer (400 steps/mm = 2.5 um/step)
  JobInfo::z_adj_steps = -20; printf("live Z: -20 steps = %d um (expect -50)\n", JobInfo::z_adj_um());
  JobInfo::z_adj_steps = 7;   printf("live Z: +7 steps = %d um (expect 18)\n", JobInfo::z_adj_um());
  JobInfo::reset();           printf("live Z after reset: %d um (expect 0)\n", JobInfo::z_adj_um());
  printf("worst time-left error after Cura's first minute: %us\n", worst);
  return 0;
}
