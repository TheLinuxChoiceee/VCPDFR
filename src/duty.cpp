#include "police.h"

namespace duty
{
bool autoCallouts = true;
int calloutMinutes = 3;

namespace
{
bool g_on = false;
double g_shiftStart = 0, g_nextWanted = 0;
Stats g_career, g_shift;

struct Station
{
  const char* name;
  float x, y, z;
  int blip = 0;
};
Station g_stations[] = {
    {"Hamlet Police Department", -2646.4f, -3536.8f, 10.4f},
};
constexpr float kLockerRange = 2.5f;

const Station* nearest(float* distance)
{
  const Vector3 here = game::pos(game::me());
  const Station* best = nullptr;
  float bestD = 1e9f;
  for (const Station& s : g_stations)
  {
    const float d = game::dist(here, game::vec(s.x, s.y, s.z));
    if (d < bestD)
      bestD = d, best = &s;
  }
  if (distance)
    *distance = bestD;
  return best;
}

void ensureBlips()
{
  for (Station& s : g_stations)
    if (!game::blipExists(s.blip))
    {
      s.blip = game::blipAdd(game::vec(s.x, s.y, s.z), "blip_style_cop_persistent", "blip_wanted_star");
      core::log("station blip for %s: id %d, exists %d", s.name, s.blip, game::blipExists(s.blip) ? 1 : 0);
    }
}

std::wstring iniPath()
{
  return core::dataDir() + L"vcpdfr.ini";
}
}

void load()
{
  core::Ini ini;
  ini.load(iniPath());
  ui::setMenuKey(ini.geti("menu_key", VK_F5));
  autoCallouts = ini.geti("auto_callouts", 1) != 0;
  calloutMinutes = std::max(1, std::min(30, ini.geti("callout_minutes", 3)));
  g_career.arrests = ini.geti("career_arrests", 0);
  g_career.citations = ini.geti("career_citations", 0);
  g_career.callouts = ini.geti("career_callouts", 0);
  g_career.shifts = ini.geti("career_shifts", 0);
  g_career.stops = ini.geti("career_stops", 0);
}

void save()
{
  core::Ini ini;
  ini.load(iniPath());
  ini.seti("menu_key", ui::menuKey());
  ini.seti("auto_callouts", autoCallouts ? 1 : 0);
  ini.seti("callout_minutes", calloutMinutes);
  ini.seti("career_arrests", g_career.arrests);
  ini.seti("career_citations", g_career.citations);
  ini.seti("career_callouts", g_career.callouts);
  ini.seti("career_shifts", g_career.shifts);
  ini.seti("career_stops", g_career.stops);
  ini.save(iniPath());
}

bool on()
{
  return g_on;
}

void set(bool want)
{
  if (want == g_on)
    return;
  g_on = want;
  if (want)
  {
    g_shift = Stats{};
    g_shiftStart = core::now();
    ++g_career.shifts;
    game::neverWanted(true);
    core::notify("You clocked in at %s. Stay safe out there.", stationName().c_str());
  }
  else
  {
    callouts::clear();
    backup::clear();
    contacts::clearAll();
    game::neverWanted(false);
    core::notify("Off duty. Shift: %d arrests, %d citations, %d calls.", g_shift.arrests, g_shift.citations,
                 g_shift.callouts);
  }
  save();
}

bool atStation()
{
  float d = 0;
  return nearest(&d) && d <= kLockerRange && !game::inVehicle(game::me());
}

std::string stationName()
{
  const Station* s = nearest(nullptr);
  return s ? s->name : "";
}

std::string stationDistance()
{
  float d = 0;
  if (!nearest(&d))
    return "-";
  return d < 1000.f ? core::fmt("%.0f m", d) : core::fmt("%.1f km", d / 1000.f);
}

void tick(double now)
{
  static double nextBlipCheck = 0;
  if (now >= nextBlipCheck)
  {
    ensureBlips();
    nextBlipCheck = now + 5.0;
  }

  if (g_on && now >= g_nextWanted)
  {
    game::neverWanted(true);
    g_nextWanted = now + 1.0;
  }

  const bool pressed = ui::keyPressed('E');
  if (!atStation())
    return;
  const Station* s = nearest(nullptr);
  const std::string prompt = core::fmt("%s locker room: press E to %s", s->name, g_on ? "go off duty" : "go on duty");
  ui::panel(-1.f, 0.86f, 0.f, {{prompt, ui::kWhite}}, 0.02f);
  if (pressed && !ui::isOpen())
    set(!g_on);
}

void shutdown()
{
  for (Station& s : g_stations)
    game::blipRemove(s.blip);
}

std::string shiftTime()
{
  if (!g_on)
    return "-";
  const int s = int(core::now() - g_shiftStart);
  return core::fmt("%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
}

Stats& career()
{
  return g_career;
}

Stats& shift()
{
  return g_shift;
}

void countArrest()
{
  ++g_career.arrests;
  ++g_shift.arrests;
  save();
}

void countCitation()
{
  ++g_career.citations;
  ++g_shift.citations;
  save();
}

void countCallout()
{
  ++g_career.callouts;
  ++g_shift.callouts;
  save();
}

void countStop()
{
  ++g_career.stops;
  ++g_shift.stops;
}
}
