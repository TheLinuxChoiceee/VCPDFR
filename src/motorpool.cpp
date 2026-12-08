// Motor pool: an officer outside the station hands out a patrol car while you are on duty.
// GTA VI's police car model names are not known, so the mod learns them: from police cars driven
// past you by officers, or from the car you sit in (menu: Settings, Use this vehicle as patrol car).
#include "police.h"

namespace motorpool
{
namespace
{
const char* const kClerkModel = "s_m_x_vb_policeambient_00";
constexpr float kRange = 2.5f;

Vector3 g_clerkAt{-2614.3f, -3537.4f, 9.3f};
Vector3 g_carAt{-2610.3f, -3537.4f, 9.3f};
float g_carHeading = 0.f;
Ped g_clerk;
Vehicle g_car;
double g_nextSpawn = 0, g_nextTask = 0, g_nextLearn = 0;
bool g_facing = false;
std::vector<uint64_t> g_models;

std::wstring iniPath()
{
  return core::dataDir() + L"vcpdfr.ini";
}

void saveModels()
{
  core::Ini ini;
  ini.load(iniPath());
  std::string list;
  for (uint64_t m : g_models)
    list += (list.empty() ? "" : ",") + core::fmt("%016llX", (unsigned long long)m);
  ini.set("patrol_car_models", list);
  ini.save(iniPath());
}

bool addModel(uint64_t m, const char* how)
{
  if (!m || std::find(g_models.begin(), g_models.end(), m) != g_models.end() || g_models.size() >= 8)
    return false;
  g_models.push_back(m);
  saveModels();
  core::log("motor pool: learned patrol car model %016llX (%s)", (unsigned long long)m, how);
  return true;
}

// Police cars driven by officers near you teach the motor pool their models.
void learn(double now)
{
  if (now < g_nextLearn || g_models.size() >= 8)
    return;
  g_nextLearn = now + 4.0;
  for (const Vehicle& v : game::nearbyVehicles(150.f, 32))
  {
    const Ped d = game::driverOf(v);
    if (game::exists(d) && !game::isPlayer(d) && game::isCop(d))
      addModel(game::model(v), "driven by an officer");
  }
}

void keepClerk(double now)
{
  const float d = game::dist(game::pos(game::me()), g_clerkAt);
  if (game::exists(g_clerk) && !game::dead(g_clerk))
  {
    if (now < g_nextTask)
      return;
    g_nextTask = now + 1.0;
    if (!game::visible(g_clerk))
      game::show(g_clerk);
    if (game::distTo(g_clerk) < 10.f)
    {
      if (!g_facing)
      {
        game::clearTasks(g_clerk, true);
        g_facing = true;
      }
      game::turnToFace(g_clerk, game::me());
      g_nextTask = now + 3.0;
      return;
    }
    g_facing = false;
    if (!game::inScenario(g_clerk))
      game::scenario(g_clerk, game::scene::kClipboard);
    g_nextTask = now + 5.0;
    return;
  }
  if (d > 80.f || d < 4.f || now < g_nextSpawn)
    return;
  g_nextSpawn = now + 60.0;
  const uint64_t key = game::modelKey(kClerkModel);
  for (const Ped& p : game::nearbyPeds(90.f, 64))
    if (game::model(p) == key && game::dist(game::pos(p), g_clerkAt) < 2.f)
    {
      g_clerk = p;
      core::log("motor pool: found the officer from an earlier copy");
      break;
    }
  if (!game::exists(g_clerk))
  {
    const bool loaded = game::loadModel(key, 3000);
    Ped p;
    const bool made = loaded && game::createPed(key, g_clerkAt, 0.f, &p);
    game::releaseModel(key);
    core::log("motor pool: officer model loaded %d, spawned %d", loaded ? 1 : 0, made ? 1 : 0);
    if (!made)
      return;
    g_clerk = p;
  }
  game::keep(g_clerk);
  game::ignoreWorld(g_clerk, true);
  game::setInvincible(g_clerk, true);
  g_nextTask = now;
}

bool carInUse()
{
  return game::exists(g_car) && (game::exists(game::driverOf(g_car)) || game::vehicleOf(game::me()) == g_car);
}

void issueCar()
{
  if (g_models.empty())
  {
    core::notify("Motor pool: no patrol car on file yet. Sit in a police car and pick Settings > Use this vehicle "
                 "as patrol car, or drive past a police car on patrol.");
    return;
  }
  if (carInUse())
  {
    core::notify("Motor pool: your patrol car is still out.");
    return;
  }
  if (game::exists(g_car))
    game::removeVehicle(g_car);
  const uint64_t key = g_models[size_t(core::randInt(0, int(g_models.size()) - 1))];
  const bool loaded = game::loadModel(key, 5000);
  Vehicle v;
  const bool made = loaded && game::createVehicle(key, g_carAt, g_carHeading, &v);
  game::releaseModel(key);
  core::log("motor pool: car %016llX loaded %d, spawned %d", (unsigned long long)key, loaded ? 1 : 0, made ? 1 : 0);
  if (!made)
  {
    core::notify("Motor pool: the patrol car could not be brought out (see vcpdfr.log).");
    return;
  }
  game::keep(v);
  g_car = v;
  core::notify("Motor pool: your patrol car is ready.");
}
}

void load()
{
  core::Ini ini;
  ini.load(iniPath());
  g_clerkAt = game::vec(ini.getf("motorpool_x", -2614.3f), ini.getf("motorpool_y", -3537.4f),
                        ini.getf("motorpool_z", 9.3f));
  g_carAt = game::vec(ini.getf("motorpool_car_x", g_clerkAt.x + 4.f), ini.getf("motorpool_car_y", g_clerkAt.y),
                      ini.getf("motorpool_car_z", g_clerkAt.z));
  g_carHeading = ini.getf("motorpool_car_heading", 0.f);
  g_models.clear();
  const std::string list = ini.get("patrol_car_models", "");
  size_t at = 0;
  while (at < list.size())
  {
    size_t end = list.find(',', at);
    if (end == std::string::npos)
      end = list.size();
    const uint64_t m = std::strtoull(list.substr(at, end - at).c_str(), nullptr, 16);
    if (m)
      g_models.push_back(m);
    at = end + 1;
  }
}

void useCurrentVehicle()
{
  const Vehicle v = game::myVehicle();
  if (!game::exists(v))
  {
    core::notify("Sit in the police car you want first.");
    return;
  }
  if (addModel(game::model(v), "your vehicle"))
    core::notify("Motor pool: this vehicle is now a patrol car.");
  else
    core::notify("Motor pool: this vehicle is already on file (or the list is full).");
}

int modelCount()
{
  return int(g_models.size());
}

void tick(double now)
{
  learn(now);
  keepClerk(now);
  if (!game::exists(g_clerk) || game::dead(g_clerk) || game::inVehicle(game::me()) ||
      game::distTo(g_clerk) > kRange)
    return;
  const bool pressed = ui::keyPressed('E');
  const std::string prompt = duty::on() ? std::string("Motor pool: press E for a patrol car")
                                        : std::string("Motor pool: go on duty to get a patrol car");
  ui::panel(-1.f, 0.86f, 0.f, {{prompt, ui::kWhite}}, 0.02f);
  if (pressed && duty::on() && !ui::isOpen())
    issueCar();
}

void shutdown()
{
  game::removePed(g_clerk);
  if (game::exists(g_car) && !carInUse())
    game::removeVehicle(g_car);
  g_car = Vehicle{};
}
}
