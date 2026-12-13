#pragma once

#include "DevDefs.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace Slic3r {

class DevFilaSystem;

/**
 * One auto-refill group: AMS slots that hold the same filament. When the active slot runs out,
 * the printer continues from the next slot of the group.
 */
struct DevFilaAutoRefillGroup
{
    // Filled from RefillInfo only; empty / unset for groups decoded from the legacy filam_bak bits.
    std::string                   filament_id;      // chain_fila, e.g. "GFG02"
    std::vector<std::string>      filament_colors;  // color.col
    std::optional<NozzleFlowType> nozzle_flow_type; // nozzle.vol
    std::optional<float>          nozzle_diameter;  // nozzle.dia, in mm
    std::string                   tag;              // device-side identity, e.g. "GFA00_2_1_C12E1FFF_H_0.4"

    // Only set for legacy filam_bak groups, which the printer reports per extruder.
    std::optional<int> extruder_id;

    std::vector<DevAmsSlotId> slots;

    bool Contains(const DevAmsSlotId& slot) const;
};

/**
 * DevFilaAutoRefillMgr - auto-refill (filament backup) groups of a printer.
 *
 * Two device protocols exist:
 * - FilaBackup: each extruder reports a filam_bak bit mask per group (X1/P1/H2D and older firmware).
 * - RefillInfo: the printer reports a "RefillInfo" array in the print status (H3C and newer firmware,
 *   advertised by fun2 bit 25). These printers leave filam_bak out.
 *
 * Follows Bambu Studio's DevFilaAutoRefillMgr; the group edit commands are not ported.
 */
class DevFilaAutoRefillMgr
{
public:
    enum class RefillVersion
    {
        FilaBackup = 0,
        RefillInfo = 1
    };

    explicit DevFilaAutoRefillMgr(DevFilaSystem* owner) : m_owner(owner) {}

    void          SetVersion(RefillVersion version) { m_version = version; }
    RefillVersion GetVersion() const { return m_version; }

    bool IsSupported() const; // the printer can do auto refill at all
    bool IsEnabled() const;   // the auto refill switch in the AMS settings is on
    bool HasRelation() const; // at least one group holds two or more slots
    bool CanShow() const;     // supported, enabled, has AMS and a real group

    // All groups. Groups that hold a single slot are included; callers decide whether to show them.
    std::vector<DevFilaAutoRefillGroup> GetGroups() const;
    // Groups usable by one extruder (RefillInfo groups are not tied to an extruder).
    std::vector<DevFilaAutoRefillGroup> GetGroups(int extruder_id) const;
    std::vector<DevFilaAutoRefillGroup> GetGroupsBySlot(const DevAmsSlotId& slot) const;
    // The other slots that can take over when `slot` runs out, in group order, without duplicates.
    std::vector<DevAmsSlotId> GetPartnerSlots(const DevAmsSlotId& slot) const;

    void ParseRefillInfo(const nlohmann::json& print_json);

private:
    std::vector<DevFilaAutoRefillGroup> GetGroupsByFilaBackup(int extruder_id) const;

private:
    DevFilaSystem*                      m_owner = nullptr;
    RefillVersion                       m_version = RefillVersion::FilaBackup;
    std::vector<DevFilaAutoRefillGroup> m_refill_info_groups; // RefillVersion::RefillInfo
};

} // namespace Slic3r
