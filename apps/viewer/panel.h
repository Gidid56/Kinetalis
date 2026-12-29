#pragma once
#include "browser.h"
#include "viewer/property_table.h"
#include <imgui.h>
#include <format>

namespace campaign_browser
{
    enum class Request { none, load, randomize };

    inline void index_control(char const* label, std::size_t& index, std::size_t count,
                              std::vector<SetupPreview> const* names = nullptr)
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
                const auto item = names ? std::format("{}   {}", i, names->at(i).name) : std::to_string(i);
                if (Selectable(item.c_str(), index == i)) index = i;
                if (index == i) SetItemDefaultFocus();
            }
            EndCombo();
        }
        PopID();
    }

    inline void campaign_control(Browser& browser)
    {
        using namespace ImGui;
        auto const& groups = studies();
        auto group = std::ranges::find(groups, campaign_name(browser.selection.id).study, &Study::name);
        std::string_view choice = browser.selection.id;
        auto study_label = [](Study const& study) {
            return study.name.empty() ? std::string{"(other)"} : std::string{study.name};
        };

        SetNextItemWidth(std::max(1.f, (GetContentRegionAvail().x - GetStyle().ItemSpacing.x) * 0.42f));
        if (BeginCombo("##study", study_label(*group).c_str()))
        {
            for (auto it = groups.begin(); it != groups.end(); ++it)
            {
                if (Selectable(study_label(*it).c_str(), it == group) && it != group)
                {
                    group = it;
                    choice = group->campaigns.front().id;
                }
                if (it == group) SetItemDefaultFocus();
            }
            EndCombo();
        }
        if (IsItemHovered()) SetTooltip("%s", study_label(*group).c_str());

        SameLine();
        SetNextItemWidth(-1);
        if (BeginCombo("##campaign", std::string{campaign_name(choice).campaign}.c_str(), ImGuiComboFlags_HeightLarge))
        {
            for (auto entry : group->campaigns)
            {
                if (Selectable(std::string{campaign_name(entry.id).campaign}.c_str(), entry.id == choice))
                    choice = entry.id;
                if (entry.id == choice) SetItemDefaultFocus();
                if (IsItemHovered()) SetTooltip("%s", entry.description.data());
            }
            EndCombo();
        }
        if (IsItemHovered())
            SetTooltip("%s", std::string{campaign_name(choice).campaign}.c_str());

        browser.browse(choice);
    }

    inline Request draw_panel(Browser& browser)
    {
        using namespace ImGui;
        if (!CollapsingHeader("Campaign", ImGuiTreeNodeFlags_DefaultOpen)) return Request::none;

        auto& selected = browser.selection;
        campaign_control(browser);

        auto const& preview = browser.preview();
        index_control("Setup", selected.setup, preview.setups.size(), &preview.setups);
        if (preview.replicates > 1)
            index_control("Replicate", selected.replicate, preview.replicates);

        Request request{};
        auto const& active = browser.active();
        if (browser.changed())
        {
            TextDisabled("Not loaded yet");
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
            SameLine();
            if (Button("Copy cmd"))
                SetClipboardText(active->command().c_str());
            if (IsItemHovered()) SetTooltip("Copy launch command:\n%s", active->command().c_str());
        }
        auto const& rows = browser.preview().setups.at(selected.setup).parameters;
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
