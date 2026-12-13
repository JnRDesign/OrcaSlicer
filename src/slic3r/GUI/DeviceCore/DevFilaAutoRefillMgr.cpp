#include "DevFilaAutoRefillMgr.h"

#include "DevExtruderSystem.h"
#include "DevFilaSystem.h"
#include "slic3r/GUI/DeviceManager.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

namespace Slic3r {

namespace {

std::optional<DevAmsSlotId> parse_refill_slot(const nlohmann::json& spool)
{
    if (!spool.is_object() || !spool.contains("pos") || !spool["pos"].is_number_integer()) {
        return std::nullopt;
    }

    // pos packs the AMS id in bits 8-15 and the slot in bits 0-7.
    const auto pos = static_cast<std::uint32_t>(spool["pos"].get<std::int64_t>());
    return DevAmsSlotId{static_cast<int>((pos >> 8) & 0xff), static_cast<int>(pos & 0xff)};
}

std::optional<NozzleFlowType> parse_refill_nozzle_flow_type(const std::string& value)
{
    if (value == "S") return NozzleFlowType::S_FLOW;
    if (value == "H") return NozzleFlowType::H_FLOW;
    if (value == "U") return NozzleFlowType::U_FLOW;
    if (value == "T") return NozzleFlowType::T_FLOW;
    if (value == "E") return NozzleFlowType::E_FLOW;
    return std::nullopt;
}

} // namespace

bool DevFilaAutoRefillGroup::Contains(const DevAmsSlotId& slot) const
{
    return std::find(slots.begin(), slots.end(), slot) != slots.end();
}

bool DevFilaAutoRefillMgr::IsSupported() const
{
    return m_owner && m_owner->GetOwner() && m_owner->GetOwner()->is_support_filament_backup;
}

bool DevFilaAutoRefillMgr::IsEnabled() const
{
    return m_owner && m_owner->IsAutoRefillEnabled();
}

bool DevFilaAutoRefillMgr::HasRelation() const
{
    const auto groups = GetGroups();
    return std::any_of(groups.begin(), groups.end(), [](const DevFilaAutoRefillGroup& group) { return group.slots.size() > 1; });
}

bool DevFilaAutoRefillMgr::CanShow() const
{
    return IsSupported() && IsEnabled() && m_owner->HasAms() && HasRelation();
}

std::vector<DevFilaAutoRefillGroup> DevFilaAutoRefillMgr::GetGroups() const
{
    if (m_version == RefillVersion::RefillInfo) {
        return m_refill_info_groups;
    }

    std::vector<DevFilaAutoRefillGroup> all_groups;
    if (!m_owner || !m_owner->GetOwner() || !m_owner->GetOwner()->GetExtderSystem()) {
        return all_groups;
    }

    for (const auto& extruder : m_owner->GetOwner()->GetExtderSystem()->GetExtruders()) {
        auto groups = GetGroupsByFilaBackup(extruder.GetExtId());
        all_groups.insert(all_groups.end(), groups.begin(), groups.end());
    }
    return all_groups;
}

std::vector<DevFilaAutoRefillGroup> DevFilaAutoRefillMgr::GetGroups(int extruder_id) const
{
    if (m_version == RefillVersion::RefillInfo) {
        return m_refill_info_groups;
    }
    return GetGroupsByFilaBackup(extruder_id);
}

std::vector<DevFilaAutoRefillGroup> DevFilaAutoRefillMgr::GetGroupsBySlot(const DevAmsSlotId& slot) const
{
    std::vector<DevFilaAutoRefillGroup> matches;
    for (auto& group : GetGroups()) {
        if (group.Contains(slot)) {
            matches.emplace_back(std::move(group));
        }
    }
    return matches;
}

std::vector<DevAmsSlotId> DevFilaAutoRefillMgr::GetPartnerSlots(const DevAmsSlotId& slot) const
{
    std::vector<DevAmsSlotId> partners;
    for (const auto& group : GetGroupsBySlot(slot)) {
        for (const auto& member : group.slots) {
            if (member != slot && std::find(partners.begin(), partners.end(), member) == partners.end()) {
                partners.emplace_back(member);
            }
        }
    }
    return partners;
}

std::vector<DevFilaAutoRefillGroup> DevFilaAutoRefillMgr::GetGroupsByFilaBackup(int extruder_id) const
{
    if (!m_owner || !m_owner->GetOwner() || !m_owner->GetOwner()->GetExtderSystem()) {
        return {};
    }

    const auto extruder = m_owner->GetOwner()->GetExtderSystem()->GetExtderById(extruder_id);
    if (!extruder) {
        return {};
    }

    const std::map<int, DevAmsSlotId> tray_map = m_owner->GetTrayIndexMap();

    std::vector<DevFilaAutoRefillGroup> groups;
    for (int fila_backup : extruder->GetFilamBackup()) {
        // GetBackupStatus() returns an unordered map; keep the slots in tray order.
        std::map<int, DevAmsSlotId> slots;
        for (const auto& [tray_id, is_valid] : DevExtder::GetBackupStatus(static_cast<unsigned int>(fila_backup))) {
            const auto it = tray_map.find(tray_id);
            if (is_valid && it != tray_map.end()) {
                slots[tray_id] = it->second;
            }
        }

        DevFilaAutoRefillGroup group;
        group.extruder_id = extruder_id;
        for (const auto& [tray_id, slot] : slots) {
            group.slots.emplace_back(slot);
        }
        groups.emplace_back(std::move(group));
    }
    return groups;
}

void DevFilaAutoRefillMgr::ParseRefillInfo(const nlohmann::json& print_json)
{
    // Incremental status pushes leave RefillInfo out; keep the last known groups then.
    if (!print_json.is_object() || !print_json.contains("RefillInfo")) {
        return;
    }

    std::vector<DevFilaAutoRefillGroup> parsed_groups;
    const auto& refill_info = print_json["RefillInfo"];
    if (!refill_info.is_array()) {
        m_refill_info_groups = std::move(parsed_groups);
        return;
    }

    for (const auto& refill_item : refill_info) {
        if (!refill_item.is_object()) {
            continue;
        }

        DevFilaAutoRefillGroup group;
        if (refill_item.contains("chain_fila") && refill_item["chain_fila"].is_string()) {
            group.filament_id = refill_item["chain_fila"].get<std::string>();
        }

        if (refill_item.contains("tag") && refill_item["tag"].is_string()) {
            group.tag = refill_item["tag"].get<std::string>();
        }

        if (refill_item.contains("color") && refill_item["color"].is_object()) {
            const auto& color = refill_item["color"];
            if (color.contains("col") && color["col"].is_array()) {
                for (const auto& value : color["col"]) {
                    if (value.is_string()) {
                        group.filament_colors.emplace_back(value.get<std::string>());
                    }
                }
            }
        }

        if (refill_item.contains("nozzle") && refill_item["nozzle"].is_object()) {
            const auto& nozzle = refill_item["nozzle"];
            // dia is reported in hundredths of a millimeter (40 = 0.4 mm).
            if (nozzle.contains("dia") && nozzle["dia"].is_number()) {
                group.nozzle_diameter = nozzle["dia"].get<float>() / 100.0f;
            }
            if (nozzle.contains("vol") && nozzle["vol"].is_string()) {
                group.nozzle_flow_type = parse_refill_nozzle_flow_type(nozzle["vol"].get<std::string>());
            }
        }

        if (refill_item.contains("spool") && refill_item["spool"].is_array()) {
            for (const auto& spool : refill_item["spool"]) {
                if (const auto slot = parse_refill_slot(spool)) {
                    group.slots.emplace_back(*slot);
                }
            }
        }

        parsed_groups.emplace_back(std::move(group));
    }

    m_refill_info_groups = std::move(parsed_groups);
}

} // namespace Slic3r
