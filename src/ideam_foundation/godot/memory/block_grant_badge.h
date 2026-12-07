#pragma once

/**
 * @file block_grant_badge.h
 * @brief Compact read/write/error grant badge button embedded inside `MemoryBlockButton`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

/**
 * @brief Color-coded badge indicating an active READ (`R`), WRITE (`W`), or conflicting grant claim.
 */
class IDEAM_FOUNDATION_API BlockGrantBadge : public godot::Button {
    GDCLASS(BlockGrantBadge, godot::Button)

private:
    int grant_index = -1;
    int access_mode = 0;
    bool has_error = false;

    void _update_appearance();

    void _on_pressed();
    void _on_mouse_entered();
    void _on_mouse_exited();

protected:
    static void _bind_methods();

public:
    BlockGrantBadge();
    ~BlockGrantBadge() override = default;

    /**
     * @brief Configures grant identity, access mode, error highlight, and optional tooltip text.
     */
    void configure(
            int p_grant_index,
            const godot::StringName& p_grant_name,
            int p_access_mode,
            bool p_has_error,
            const godot::String& p_tooltip_text = godot::String());

    /** @brief Returns the index of the associated emulated grant. */
    [[nodiscard]] int get_grant_index() const { return grant_index; }
    /** @brief Returns the access mode (`0` = READ, `1` = WRITE). */
    [[nodiscard]] int get_access_mode() const { return access_mode; }
    /** @brief Returns `true` when the associated grant reports validation errors. */
    [[nodiscard]] bool get_has_error() const { return has_error; }
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
