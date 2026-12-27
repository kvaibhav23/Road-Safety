// Laptop runner: the real firmware core inside the virtual world. No window, only numbers.
//   sanket scenarios SEEDS OUT.csv [ONLY]   sanket sweep FIRST LAST   sanket batch OUT.csv   sanket oncoming N
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <thread>
#include "constants.h"
#include "scenario.h"
#include "scenarios_gen.h"
using namespace sim;

static void parallel(int n, const std::function<void(int)>& f) {
  std::atomic<int> next{0};
  std::vector<std::thread> t;
  const int cores = std::max(1, int(std::thread::hardware_concurrency()) - 1);
  for (int k = 0; k < cores; k++) t.emplace_back([&] { for (int i; (i = next++) < n;) f(i); });
  for (auto& x : t) x.join();
}

static int scenarios(int seeds, const char* out, const char* only) {
  std::vector<std::pair<int, int>> jobs;
  for (int s = 0; s < kScenarioCount; s++) if (!only || !strcmp(only, kScenarios[s].id)) for (int k = 1; k <= seeds; k++) jobs.push_back({s, k});
  std::vector<Result> res(jobs.size());
  parallel(int(jobs.size()), [&](int i) { res[size_t(i)] = runScenario(kScenarios[jobs[size_t(i)].first].id, uint64_t(jobs[size_t(i)].second)); });
  FILE* f = fopen(out, "w");
  fprintf(f, "scenario,name,seed,check,expected,measured,result,made_by\n");
  int bad = 0;
  std::map<std::string, std::vector<const Result*>> by;
  for (const Result& r : res) {
    by[r.id].push_back(&r);
    for (const CheckRow& c : r.rows)
      fprintf(f, "%s,\"%s\",%d,%s,\"%s\",\"%s\",%s,\"simulation, real firmware\"\n", r.id.c_str(), r.name.c_str(), int(r.seed), c.check.c_str(), c.expected.c_str(), c.measured.c_str(),
              c.recordOnly ? "recorded" : c.pass ? "pass" : "FAIL");
  }
  fclose(f);
  for (auto& [id, list] : by) {
    int ok = 0;
    for (auto* r : list) ok += r->pass;
    bad += int(list.size()) - ok;
    const bool judged = std::any_of(list[0]->rows.begin(), list[0]->rows.end(), [](const CheckRow& c) { return !c.recordOnly; });
    if (judged) printf("%s %-46s %d of %d seeds %s\n", id.c_str(), list[0]->name.c_str(), ok, int(list.size()), ok == int(list.size()) ? "pass" : "  <-- FAIL");
    else printf("%s %-46s recorded, not judged: a known limit\n", id.c_str(), list[0]->name.c_str());
    for (size_t c = 0; c < list[0]->rows.size(); c++) {
      printf("      %-38s want %-34s got", list[0]->rows[c].check.c_str(), list[0]->rows[c].expected.c_str());
      for (auto* r : list) { printf(" %s%s |", r->rows[c].pass ? "" : "!! ", r->rows[c].measured.c_str()); if (list[0]->rows[c].measured.size() > 24) break; }
      printf("\n");
    }
  }
  printf("\n%s\n", bad ? "SOME CHECKS FAILED" : "ALL SCENARIOS PASS");
  return bad != 0;
}

static int sweep(int a, int b) {                              // how often would other seeds pass? Printed as it is, nothing hidden
  const char* quick[] = {"S01", "S02", "S03", "S04", "S05", "S06", "S07", "S08", "S10", "S12"};
  std::vector<std::pair<int, int>> jobs;
  for (int s = 0; s < 10; s++) for (int k = a; k <= b; k++) jobs.push_back({s, k});
  std::vector<Result> res(jobs.size());
  parallel(int(jobs.size()), [&](int i) { res[size_t(i)] = runScenario(quick[jobs[size_t(i)].first], uint64_t(jobs[size_t(i)].second)); });
  printf("scenario,seeds,passed,failed_checks\n");
  for (int s = 0; s < 10; s++) {
    int ok = 0, n = 0;
    std::map<std::string, int> why;
    for (size_t i = 0; i < jobs.size(); i++) if (jobs[i].first == s) { n++; ok += res[i].pass; for (auto& c : res[i].rows) if (!c.pass) why[c.check]++; }
    std::string w;
    for (auto& [k, v] : why) w += (w.empty() ? "" : "; ") + k + " x" + std::to_string(v);
    printf("%s,%d,%d,%s\n", quick[s], n, ok, w.c_str());
  }
  return 0;
}

static int batch(const char* out) {
  FILE* f = fopen(out, "w");
  fprintf(f, "condition,speed_kmh,runs,warned_in_time_percent,expected_percent,difference,warned_at_all_percent,first_voice_mean_m,first_voice_p05_m,first_voice_p95_m,stopping_distance_m,made_by\n");
  int bad = 0;
  for (int cond = 0; cond < 3; cond++) {
    for (int s = 0; s < 4; s++) {
      if (cond == 2 && kBatchSpeeds[s] != 100) continue;
      const int N = kBatchRuns;
      std::vector<Approach> a(static_cast<size_t>(N));
      parallel(N, [&](int i) { a[size_t(i)] = approach(kBatchSpeeds[s], cond == 1, uint64_t(100000 * (cond * 4 + s + 1) + i), cond == 2 ? "beside18" : "1"); });
      int inTime = 0, warned = 0;
      std::vector<double> d;
      for (auto& x : a) { inTime += x.inTime; warned += x.warned; if (x.warned) d.push_back(x.firstM); }
      std::sort(d.begin(), d.end());
      double mean = 0;
      for (double q : d) mean += q / double(d.size());
      const double pc = 100.0 * inTime / N, stop = sanket::stoppingDistanceM(kBatchSpeeds[s]);
      const char* names[] = {"clear", "trucks_between", "parked_18m_beside_road (false warnings)"};
      const double want = cond < 2 ? kBatchExpected[cond][s] : 65, diff = (cond < 2 ? pc : 100.0 * warned / N) - want;
      if (cond < 2 && std::fabs(diff) > 3) bad++;
      fprintf(f, "%s,%d,%d,%.1f,%.1f,%+.1f,%.1f,%.1f,%.1f,%.1f,%.1f,\"simulation, real firmware\"\n", names[cond], kBatchSpeeds[s], N, pc, want, diff, 100.0 * warned / N, mean,
              d.empty() ? 0 : d[d.size() / 20], d.empty() ? 0 : d[d.size() * 19 / 20], stop);
      printf("%-40s %3d km/h  %s %5.1f %%  (study %5.1f, difference %+.1f)%s  first voice mean %.0f m, stopping %.0f m\n", names[cond], kBatchSpeeds[s], cond < 2 ? "warned in time" : "warned wrongly", cond < 2 ? pc : 100.0 * warned / N, want, diff,
             cond < 2 && std::fabs(diff) > 3 ? "  <-- outside 3 points" : "", mean, stop);
    }
  }
  fclose(f);
  return bad != 0;
}

static int oncoming(int n) {
  std::atomic<int> warned{0};
  parallel(n, [&](int i) { if (approach(kBatchSpeeds[i % 4], false, uint64_t(900000 + i), "1", "-1").warned) warned++; });
  printf("passes,wrong_warnings,made_by\n%d,%d,\"simulation, real firmware\"\n", n, int(warned));
  return warned != 0;
}

// Long stops: after about 5 minutes the 1 % radio limit makes the messages rarer. How much does that cost?
static int longstop(int n) {
  printf("condition,speed_kmh,runs,standing_s,warned_in_time_percent,made_by\n");
  for (int cond = 0; cond < 2; cond++) for (int s = 0; s < 4; s++) for (int stood : {0, 1200}) {
    std::atomic<int> ok{0};
    parallel(n, [&](int i) { if (approach(kBatchSpeeds[s], cond == 1, uint64_t(2000000 + 10000 * s + i), "1", "1", stood).inTime) ok++; });
    printf("%s,%d,%d,%d,%.1f,\"simulation, real firmware\"\n", cond ? "trucks_between" : "clear", kBatchSpeeds[s], n, stood, 100.0 * ok / n);
  }
  return 0;
}

// S11 with other gaps: how far behind must a car at 100 km/h be, to stop when a truck brakes hard from 60?
static int gaps(int n) {
  printf("gap_m,runs,first_voice_mean_m,stopped_in_time_percent,mean_hit_kmh,made_by\n");
  for (int g : {80, 120, 160, 200, 240, 280, 320}) {
    std::atomic<int> ok{0};
    std::vector<double> v(size_t(n), -1), h(size_t(n), 0);
    parallel(n, [&](int i) {
      Options o; o.scenario = "S11"; o.seed = uint64_t(500 + i); o.rearGapM = g;
      auto w = build(o); w->run(90);
      const Vehicle& c = *w->cars[size_t(w->watch)];
      v[size_t(i)] = c.firstVoiceM; if (c.hit) h[size_t(i)] = c.hitKmh; else ok++;
    });
    double mv = 0, mh = 0; int nv = 0;
    for (double x : v) if (x >= 0) { mv += x; nv++; }
    for (double x : h) mh += x;
    printf("%d,%d,%.0f,%.0f,%.0f,\"simulation, real firmware\"\n", g, n, nv ? mv / nv : -1, 100.0 * ok / n, ok < n ? mh / (n - ok) : 0);
  }
  return 0;
}

// Truck N metres to the left of the car's line, car at 100 km/h: how many cars are warned? 10 m = truck on the shoulder, car in the fast lane (must be warned). 18 m = parked beside the road (should not)
static int beside(int n) {
  printf("metres_beside,runs,warned_percent,made_by\n");
  for (int m : {0, 7, 10, 18, 25}) {
    std::atomic<int> w{0};
    const std::string lane = "beside" + std::to_string(m);
    parallel(n, [&](int i) { if (approach(100, false, uint64_t(3000000 + i), lane.c_str()).warned) w++; });
    printf("%d,%d,%.1f,\"simulation, real firmware\"\n", m, n, 100.0 * w / n);
  }
  return 0;
}

int main(int argc, char** argv) {
  const std::string cmd = argc > 1 ? argv[1] : "";
  if (cmd == "scenarios" && argc > 3) return scenarios(atoi(argv[2]), argv[3], argc > 4 ? argv[4] : nullptr);
  if (cmd == "sweep" && argc > 3) return sweep(atoi(argv[2]), atoi(argv[3]));
  if (cmd == "batch" && argc > 2) return batch(argv[2]);
  if (cmd == "oncoming") return oncoming(argc > 2 ? atoi(argv[2]) : 1000);
  if (cmd == "longstop") return longstop(argc > 2 ? atoi(argv[2]) : 1000);
  if (cmd == "gaps") return gaps(argc > 2 ? atoi(argv[2]) : 200);
  if (cmd == "beside") return beside(argc > 2 ? atoi(argv[2]) : 1000);
  fprintf(stderr, "usage: sanket scenarios SEEDS OUT.csv [ONLY] | sweep FIRST LAST | batch OUT.csv | oncoming N | longstop N | gaps N | beside N\n");
  return 2;
}
