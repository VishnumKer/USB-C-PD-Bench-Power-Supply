// PPS output correction: decides how far to move the request so the measured output matches the setting.
#pragma once

constexpr int TRIM_STEP_MV = 20;       // PPS request resolution
constexpr int TRIM_MAX_MV = 200;       // never ask for more than this above or below the setting
constexpr int TRIM_DEADBAND_MV = 12;   // over half a step, so the loop does not hunt
constexpr int TRIM_FAULT_MV = 300;     // further off than this is not a small charger error: hold

// errMv = setting - measured
constexpr int nextTrim(int trim, int errMv) {
  return errMv > TRIM_FAULT_MV || errMv < -TRIM_FAULT_MV ? trim
       : errMv > TRIM_DEADBAND_MV  ? (trim + TRIM_STEP_MV > TRIM_MAX_MV ? TRIM_MAX_MV : trim + TRIM_STEP_MV)
       : errMv < -TRIM_DEADBAND_MV ? (trim - TRIM_STEP_MV < -TRIM_MAX_MV ? -TRIM_MAX_MV : trim - TRIM_STEP_MV)
       : trim;
}

static_assert(nextTrim(0, 5) == 0, "inside deadband");
static_assert(nextTrim(0, -80) == -20, "output high: ask for less");
static_assert(nextTrim(0, 80) == 20, "output low: ask for more");
static_assert(nextTrim(TRIM_MAX_MV, 80) == TRIM_MAX_MV, "upper cap");
static_assert(nextTrim(-TRIM_MAX_MV, -80) == -TRIM_MAX_MV, "lower cap");
static_assert(nextTrim(40, 2000) == 40, "fault: hold");
