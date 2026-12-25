#pragma once
#include "browser.h"
#include "viewer/property_table.h"
#include <imgui.h>
#include <format>

namespace campaign_browser
{
    enum class Request { none, load, randomize };

    inline void index_control(char const* label, std::size_t& index, std::size_t count,
                              std::vector<std::string> const* names = nullptr)
    {
        using namespace ImGui;
        PushID(label);
        BeginDisabled(index == 0);
        if (ArrowButton("prev", ImGuiDir_Left)) --index;
        EndDisabled();
        SameLine();
        BeginDisabled(index + 1 >= count);
        if (ArrowButton("next", ImGuiDir_Right)) ++index;
        EndDisabled();
        SameLine();
        SetNextItemWidth(-1);
        const auto title = std::format("{} {} ({} total)", label, index, count);
        if (BeginCombo("##index", title.c_str()))
        {
            for (std::size_t i{}; i < count; ++i)
            {
                const auto item = names ? std::format("{}   {}", i, names->at(i)) : std::to_string(i);
                if (Selectable(item.c_str(), index == i)) index = i;
                if (index == i) SetItemDefaultFocus();
            }
            EndCombo();
        }
        PopID();
    }

    inline Request draw_panel(Browser& browser, Parameters const& loaded)
    {
        using namespace ImGui;
        if (!CollapsingHeader("Campaign", ImGuiTreeNodeFlags_DefaultOpen)) return Request::none;

        auto& selected = browser.selection;
        SetNextItemWidth(-1);
        if (BeginCombo("##campaign", selected.id.c_str(), ImGuiComboFlags_HeightLarge))
        {
            std::string_view choice;
            cli::grouped_campaigns([](char const* title) { TextDisabled("%s", title); },
                [&](catalogue::Entry entry) {
                    if (Selectable(entry.id.data(), entry.id == selected.id)) choice = entry.id;
                    if (entry.id == selected.id) SetItemDefaultFocus();
                    if (IsItemHovered()) SetTooltip("%s", entry.description.data());
                });
            EndCombo();
            if (!choice.empty()) browser.browse(choice);
        }

        auto const& preview = browser.preview();
        TextWrapped("%s  /  %s", preview.algorithm.data(), preview.entry.description.data());
        index_control("Setup", selected.setup, preview.setups.size(), &preview.setups);
        TextWrapped("%s", preview.setups.at(selected.setup).c_str());
        if (preview.replicates > 1)
            index_control("Replicate", selected.replicate, preview.replicates);

        Request request{};
        auto const& active = browser.active();
        if (browser.changed())
        {
            if (active)
                TextWrapped("Still loaded: %s, setup %zu, replicate %zu",
                    active->id.c_str(), active->setup, active->replicate);
            if (preview.entry.kind == catalogue::Kind::research)
                TextWrapped("Research setup. Check available memory before loading.");
            if (Button("Load paused")) request = Request::load;
            if (active)
            {
                SameLine();
                if (Button("Cancel")) browser.cancel();
            }
        }
        else
        {
            if (Button("Restart")) request = Request::load;
            if (IsItemHovered()) SetTooltip("Reset to the same initial state and pause");
            SameLine();
            if (Button("New seed")) request = Request::randomize;
            if (IsItemHovered()) SetTooltip("Restart paused with a fresh campaign seed");
            if (Button("Copy command"))
                SetClipboardText(active->command().c_str());
            if (IsItemHovered()) SetTooltip("%s", active->command().c_str());
        }
        auto const& rows = browser.changed() ? preview.values.at(selected.setup) : loaded;
        if (!rows.empty() && TreeNodeEx("parameters", ImGuiTreeNodeFlags_SpanAvailWidth,
                "%s", browser.changed() ? "Preview parameters" : "Setup parameters"))
        {
            if (viewer::ui::begin_properties("Setup values", true))
            {
                for (auto const& [name, value] : rows)
                    viewer::ui::property_row(name, value);
                EndTable();
            }
            TreePop();
        }
        return request;
    }
}
