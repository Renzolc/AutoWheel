#pragma once

#include <RE/Skyrim.h>
#include <REL/Relocation.h>
#include <SKSE/SKSE.h>

#undef min
#undef max

#include <spdlog/sinks/basic_file_sink.h>
#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <functional>
#include <thread>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

using namespace std::literals;
namespace logger = SKSE::log;
