#include "Detection.h"
#include "Layout.h"
#include "MagicMenuFilter.h"
#include "Serialization.h"
#include "Settings.h"
#include "SettingsUI.h"
#include "Wheel.h"

namespace
{
    void InitializeLogging()
    {
        auto path = SKSE::log::log_directory();
        if (!path) {
            return;
        }
        *path /= "Renzo-AutoWheel.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto log = std::make_shared<spdlog::logger>("global log", std::move(sink));
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(log));
        spdlog::set_pattern("[%T] [%l] %v");
    }

    void OnMessage(SKSE::MessagingInterface::Message* a_msg)
    {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            AW::Wheel::Install();
            AW::SettingsUI::Install();
            AW::MagicMenuFilter::Install();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            AW::Detector::Get().Rescan();
            break;
        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    InitializeLogging();
    SKSE::Init(a_skse);
    logger::info("Renzo-AutoWheel " AW_VERSION_STRING " (Address Library, Skyrim 1.7.104)");
    AW::Settings::Get().Load();
    AW::Layouts::LoadGlobal();
    AW::Serialization::Install();
    if (auto* messaging = SKSE::GetMessagingInterface()) {
        messaging->RegisterListener(OnMessage);
    }
    return true;
}
