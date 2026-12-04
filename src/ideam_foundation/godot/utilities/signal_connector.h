#pragma once

/**
 * @file signal_connector.h
 * @brief Declarative Resource that connects/disconnects signals between two scene subtrees.
 *
 * @note Thread-safety: Signal connection and disconnection must execute on the Godot main thread.
 */

#include "export.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

/**
 * @brief Stores parallel node/method/signal mappings for batch signal wiring across scene roots.
 */
class IDEAM_FOUNDATION_API SignalConnector : public godot::Resource {
    GDCLASS(SignalConnector, godot::Resource)

private:
    godot::TypedArray<godot::String> source_targets_;
    godot::TypedArray<godot::String> source_target_functions_;
    godot::TypedArray<godot::String> destinations_;
    godot::TypedArray<godot::String> destination_signals_;

protected:
    static void _bind_methods();

public:
    SignalConnector()           = default;
    ~SignalConnector() override = default;

    /**
     * @brief Sets the array of listener node paths (relative to `source_root`, or `"root"`).
     */
    void set_source_targets(const godot::TypedArray<godot::String> &p_targets);

    /**
     * @brief Returns the configured listener node paths.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_source_targets() const;

    /**
     * @brief Sets the callback method names on each listener node.
     */
    void set_source_target_functions(const godot::TypedArray<godot::String> &p_functions);

    /**
     * @brief Returns the configured callback method names.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_source_target_functions() const;

    /**
     * @brief Sets the array of emitter node paths (relative to `destination_root`, or `"root"`).
     */
    void set_destinations(const godot::TypedArray<godot::String> &p_destinations);

    /**
     * @brief Returns the configured emitter node paths.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_destinations() const;

    /**
     * @brief Sets the signal names emitted by each destination node.
     */
    void set_destination_signals(const godot::TypedArray<godot::String> &p_signals);

    /**
     * @brief Returns the configured destination signal names.
     */
    [[nodiscard]] godot::TypedArray<godot::String> get_destination_signals() const;

    /**
     * @brief Appends a new signal connection entry.
     * @param p_source Relative path to listener node under `source_root` (or `"root"`).
     * @param p_source_function Callback method name on the listener node.
     * @param p_destination Relative path to emitter node under `destination_root` (or `"root"`).
     * @param p_destination_signal Signal name on the emitter node.
     */
    void add_signal_connection(
            const godot::String &p_source,
            const godot::String &p_source_function,
            const godot::String &p_destination,
            const godot::String &p_destination_signal);

    /**
     * @brief Removes the signal connection entry at index `p_id` if in range.
     * @param p_id Zero-based entry index.
     */
    void remove_signal_connection_at(int p_id);

    /**
     * @brief Connects all valid mapped signals if not already connected.
     * @param p_source_root Root node used to resolve listener nodes (`source_targets`).
     * @param p_destination_root Root node used to resolve emitter nodes (`destinations`).
     */
    void connect_signals(godot::Node *p_source_root, godot::Node *p_destination_root);

    /**
     * @brief Disconnects all valid mapped signals that are currently connected.
     * @param p_source_root Root node used to resolve listener nodes (`source_targets`).
     * @param p_destination_root Root node used to resolve emitter nodes (`destinations`).
     */
    void disconnect_signals(godot::Node *p_source_root, godot::Node *p_destination_root);
};

} // namespace ideam::godot_ext
