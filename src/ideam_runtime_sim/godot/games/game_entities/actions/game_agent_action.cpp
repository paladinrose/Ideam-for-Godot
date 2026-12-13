#include "godot/games/game_entities/actions/game_agent_action.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Explicit includes for static resolution
#include "godot/games/gameplay/gameplay_style.h"
#include "godot/games/game_entities/game_piece.h"
#include "godot/games/game_entities/actions/game_interaction.h"

namespace ideam::godot_ext {

void GameAgentAction::_bind_methods() {
    // Signals
    ADD_SIGNAL(godot::MethodInfo("game_piece_added", godot::PropertyInfo(godot::Variant::OBJECT, "new_piece", godot::PROPERTY_HINT_NODE_TYPE, "GamePiece")));
    ADD_SIGNAL(godot::MethodInfo("game_piece_removed", godot::PropertyInfo(godot::Variant::OBJECT, "removed", godot::PROPERTY_HINT_NODE_TYPE, "GamePiece")));
    
    ADD_SIGNAL(godot::MethodInfo("started"));
    ADD_SIGNAL(godot::MethodInfo("entered_interaction", godot::PropertyInfo(godot::Variant::OBJECT, "interaction", godot::PROPERTY_HINT_NODE_TYPE, "GameInteraction")));
    ADD_SIGNAL(godot::MethodInfo("sequence_stepped", godot::PropertyInfo(godot::Variant::INT, "current_step")));
    ADD_SIGNAL(godot::MethodInfo("sequence_step_added", godot::PropertyInfo(godot::Variant::INT, "id")));
    ADD_SIGNAL(godot::MethodInfo("sequence_step_removed", godot::PropertyInfo(godot::Variant::INT, "id")));
    ADD_SIGNAL(godot::MethodInfo("exited_interaction", godot::PropertyInfo(godot::Variant::OBJECT, "interaction", godot::PROPERTY_HINT_NODE_TYPE, "GameInteraction")));
    
    ADD_SIGNAL(godot::MethodInfo("interrupted"));
    ADD_SIGNAL(godot::MethodInfo("failed"));
    ADD_SIGNAL(godot::MethodInfo("completed"));
    ADD_SIGNAL(godot::MethodInfo("action_applied", godot::PropertyInfo(godot::Variant::INT, "value")));

    // Properties
    godot::ClassDB::bind_method(godot::D_METHOD("set_game_pieces", "game_pieces"), &GameAgentAction::set_game_pieces);
    godot::ClassDB::bind_method(godot::D_METHOD("get_game_pieces"), &GameAgentAction::get_game_pieces);
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::ARRAY, "game_pieces", godot::PROPERTY_HINT_ARRAY_TYPE, "GamePiece"), "set_game_pieces", "get_game_pieces");

    godot::ClassDB::bind_method(godot::D_METHOD("set_priority", "priority"), &GameAgentAction::set_priority);
    godot::ClassDB::bind_method(godot::D_METHOD("get_priority"), &GameAgentAction::get_priority);
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::INT, "priority"), "set_priority", "get_priority");

    godot::ClassDB::bind_method(godot::D_METHOD("set_sequence", "sequence"), &GameAgentAction::set_sequence);
    godot::ClassDB::bind_method(godot::D_METHOD("get_sequence"), &GameAgentAction::get_sequence);
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::ARRAY, "sequence"), "set_sequence", "get_sequence");

    godot::ClassDB::bind_method(godot::D_METHOD("set_competes_with_groups", "competes_with_groups"), &GameAgentAction::set_competes_with_groups);
    godot::ClassDB::bind_method(godot::D_METHOD("get_competes_with_groups"), &GameAgentAction::get_competes_with_groups);
    ADD_PROPERTY(godot::PropertyInfo(godot::Variant::ARRAY, "competes_with_groups"), "set_competes_with_groups", "get_competes_with_groups");

    // Methods
    godot::ClassDB::bind_method(godot::D_METHOD("get_current_value"), &GameAgentAction::get_current_value);
    godot::ClassDB::bind_method(godot::D_METHOD("start_action", "target_id"), &GameAgentAction::start_action, DEFVAL(-1));
    godot::ClassDB::bind_method(godot::D_METHOD("start_targeted_action", "target"), &GameAgentAction::start_targeted_action);
    godot::ClassDB::bind_method(godot::D_METHOD("add_sequence_step", "new_sequence_step"), &GameAgentAction::add_sequence_step);
    godot::ClassDB::bind_method(godot::D_METHOD("remove_sequence_step_at", "id"), &GameAgentAction::remove_sequence_step_at);
    godot::ClassDB::bind_method(godot::D_METHOD("new_piece_step", "sequence_step"), &GameAgentAction::new_piece_step);
    godot::ClassDB::bind_method(godot::D_METHOD("add_piece_step", "sequence_step", "new_step"), &GameAgentAction::add_piece_step);
    godot::ClassDB::bind_method(godot::D_METHOD("remove_piece_step_at", "sequence_step", "id"), &GameAgentAction::remove_piece_step_at);
    godot::ClassDB::bind_method(godot::D_METHOD("target_for_sequence", "target"), &GameAgentAction::target_for_sequence);
    godot::ClassDB::bind_method(godot::D_METHOD("sequence_step_forward"), &GameAgentAction::sequence_step_forward);
    godot::ClassDB::bind_method(godot::D_METHOD("sequence_step_backward"), &GameAgentAction::sequence_step_backward);
    godot::ClassDB::bind_method(godot::D_METHOD("sequence_step", "id"), &GameAgentAction::sequence_step);
    godot::ClassDB::bind_method(godot::D_METHOD("end_action"), &GameAgentAction::end_action);
    godot::ClassDB::bind_method(godot::D_METHOD("interrupt_action"), &GameAgentAction::interrupt_action);
    godot::ClassDB::bind_method(godot::D_METHOD("fail_action", "margin_of_failure"), &GameAgentAction::fail_action);
    godot::ClassDB::bind_method(godot::D_METHOD("complete_action", "margin_of_victory"), &GameAgentAction::complete_action);
    godot::ClassDB::bind_method(godot::D_METHOD("apply_action_value"), &GameAgentAction::apply_action_value);
    godot::ClassDB::bind_method(godot::D_METHOD("_finalize_current_step"), &GameAgentAction::_finalize_current_step);
    
    godot::ClassDB::bind_method(godot::D_METHOD("gather_game_piece_titles"), &GameAgentAction::gather_game_piece_titles);
    godot::ClassDB::bind_method(godot::D_METHOD("add_game_piece", "new_game_piece"), &GameAgentAction::add_game_piece);
    godot::ClassDB::bind_method(godot::D_METHOD("get_game_piece_id", "game_piece"), &GameAgentAction::get_game_piece_id);
    godot::ClassDB::bind_method(godot::D_METHOD("has_game_piece", "game_piece"), &GameAgentAction::has_game_piece);
    godot::ClassDB::bind_method(godot::D_METHOD("remove_game_piece", "game_piece"), &GameAgentAction::remove_game_piece);
    godot::ClassDB::bind_method(godot::D_METHOD("remove_game_piece_at", "game_piece_ID"), &GameAgentAction::remove_game_piece_at);
}

GameAgentAction::GameAgentAction() {}
GameAgentAction::~GameAgentAction() {}

// Setters / Getters
void GameAgentAction::set_game_pieces(const godot::TypedArray<GamePiece>& p_pieces) { 
    if (p_pieces == game_pieces) return;
    game_pieces = p_pieces; 
}
godot::TypedArray<GamePiece> GameAgentAction::get_game_pieces() const { return game_pieces; }

void GameAgentAction::set_priority(int p_priority) { 
    if (p_priority == priority) return;
    priority = p_priority; 
}
int GameAgentAction::get_priority() const { return priority; }

void GameAgentAction::set_competes_with_groups(const godot::TypedArray<godot::String>& p_groups) { 
    if (p_groups == competes_with_groups) return;
    competes_with_groups = p_groups; 
}
godot::TypedArray<godot::String> GameAgentAction::get_competes_with_groups() const { return competes_with_groups; }

void GameAgentAction::set_sequence(const godot::Array& p_sequence) { 
    if (p_sequence == sequence) return;
    sequence = p_sequence; 
}
godot::Array GameAgentAction::get_sequence() const { return sequence; }

int GameAgentAction::get_current_sequence_id() const { return current_sequence_id; }
bool GameAgentAction::get_in_progress() const { return in_progress; }

// Class Functions
int GameAgentAction::get_current_value() {
    if (!in_progress || current_sequence_id < 0 || current_sequence_id >= sequence.size()) {
        return 0;
    }
    
    godot::Array step = sequence[current_sequence_id];
    current_value = 0;
    
    for (int i = 0; i < step.size(); ++i) {
        godot::Variant piece_step_var = step[i];
        
        if (piece_step_var.get_type() != godot::Variant::DICTIONARY) continue;
        
        godot::Dictionary piece_step = piece_step_var;
        if (!piece_step.has(0) || !piece_step.has("actions")) continue;
        
        int piece_index = piece_step[0];
        if (piece_index < 0 || piece_index >= game_pieces.size()) continue;

        GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[piece_index]);
        if (!piece) continue;

        if (sequence_targets.size() > 0 && !sequence_targets.has(piece)) {
            continue;
        }
        
        godot::Array actions_array = piece_step["actions"];
        int iter_size = piece_step.size();
        
        for (int aid = 1; aid < iter_size; ++aid) {
            if (aid >= actions_array.size()) break;
            int action_id = actions_array[aid];
            current_value += piece->get_action_value(action_id);
        }
    }
    
    return current_value;
}

// Action Functions
void GameAgentAction::start_action(int target_id) {
    if (!get_enabled()) return;
    
    if (target_id >= 0 && target_id < game_pieces.size()) {
        GamePiece* target = godot::Object::cast_to<GamePiece>(game_pieces[target_id]);
        start_targeted_action(target);
        return;
    }
    
    sequence_targets.clear();
    in_progress = true;
    emit_signal("started");
    sequence_step(0);
}

void GameAgentAction::start_targeted_action(GamePiece* target) {
    if (!get_enabled() || !target) return;
    
    if (in_progress) {
        target_for_sequence(target);
        return;
    }
    
    in_progress = true;
    sequence_targets.clear();
    target_for_sequence(target);
    emit_signal("started");
    sequence_step(0);
}

// Sequence Functions
void GameAgentAction::add_sequence_step(const godot::Array& new_sequence_step) {
    sequence.append(new_sequence_step);
    emit_signal("sequence_step_added", sequence.size() - 1);
}

void GameAgentAction::remove_sequence_step_at(int id) {
    if (id < 0 || id >= sequence.size()) return;
    sequence.remove_at(id);
    emit_signal("sequence_step_removed", id);
}

void GameAgentAction::new_piece_step(int sequence_step) {
    add_piece_step(sequence_step, godot::Array());
}

void GameAgentAction::add_piece_step(int sequence_step, const godot::Array& new_step) {
    if (sequence_step < 0 || sequence_step >= sequence.size()) return;
    
    godot::Array step_array = sequence[sequence_step];
    if (!step_array.has(new_step)) {
        step_array.append(new_step);
        sequence[sequence_step] = step_array;
    }
}

void GameAgentAction::remove_piece_step_at(int sequence_step, int id) {
    if (sequence_step < 0 || sequence_step >= sequence.size()) return;
    godot::Array step_array = sequence[sequence_step];
    if (id >= 0 && id < step_array.size()) {
        step_array.remove_at(id);
        sequence[sequence_step] = step_array;
    }
}

void GameAgentAction::target_for_sequence(GamePiece* target) {
    if (!in_progress || !target) return;
    if (!sequence_targets.has(target)) {
        sequence_targets.append(target);
    }
}

void GameAgentAction::sequence_step_forward() { sequence_step(current_sequence_id + 1); }
void GameAgentAction::sequence_step_backward() { sequence_step(current_sequence_id - 1); }

void GameAgentAction::sequence_step(int id) {
    if (id < 0 || id >= sequence.size()) return;
    
    if (current_sequence_id >= 0 && current_sequence_id < sequence.size()) {
        _finalize_current_step();
    }
    
    current_sequence_id = id;
    godot::Array step = sequence[id];
    
    for (int i = 0; i < step.size(); ++i) {
        godot::Variant piece_step_var = step[i];
        if (piece_step_var.get_type() != godot::Variant::DICTIONARY) continue;
        
        godot::Dictionary piece_step = piece_step_var;
        if (!piece_step.has(0) || !piece_step.has("actions")) continue;
        
        int piece_index = piece_step[0];
        if (piece_index < 0 || piece_index >= game_pieces.size()) continue;

        GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[piece_index]);
        if (!piece || (sequence_targets.size() > 0 && !sequence_targets.has(piece))) continue;

        godot::Array actions_array = piece_step["actions"];
        int iter_size = piece_step.size();
        
        for (int aid = 1; aid < iter_size; ++aid) {
            if (aid >= actions_array.size()) break;
            int action_id = actions_array[aid];
            piece->take_action(action_id);
        }
    }
    
    emit_signal("sequence_stepped", id);
}

void GameAgentAction::end_action() {
    if (current_sequence_id >= 0 && current_sequence_id < sequence.size()) {
        _finalize_current_step();
        current_sequence_id = -1;
    }
    in_progress = false;
    sequence_targets.clear();
}

void GameAgentAction::interrupt_action() {
    end_action();
    emit_signal("interrupted");
}

void GameAgentAction::fail_action(int margin_of_failure) {
    end_action();
    emit_signal("failed");
}

void GameAgentAction::complete_action(int margin_of_victory) {
    end_action();
    emit_signal("completed");
}

void GameAgentAction::action_consequences(int score, const godot::Dictionary& consequences) {
    GameEntity::action_consequences(score, consequences);

    if (consequences.has("step_sequence")) {
        godot::Variant step_val = consequences["step_sequence"];
        if (step_val.get_type() == godot::Variant::STRING) {
            godot::String step_to = step_val;
            if (step_to == "forward") sequence_step_forward();
            else if (step_to == "backward") sequence_step_backward();
            else if (step_to == "score") sequence_step(score);
        } else {
            sequence_step(step_val);
        }
    }
    
    if (consequences.has("set_priority")) {
        godot::Variant prio_val = consequences["set_priority"];
        if (prio_val.get_type() == godot::Variant::STRING) {
            godot::String prio_str = prio_val;
            if (prio_str == "score") priority = score;
            else if (prio_str == "-score") priority = -score;
        } else {
            priority = prio_val;
        }
    }
    
    if (consequences.has("change_priority")) {
        godot::Variant prio_val = consequences["change_priority"];
        if (prio_val.get_type() == godot::Variant::STRING) {
            godot::String prio_str = prio_val;
            if (prio_str == "score") priority += score;
            else if (prio_str == "-score") priority -= score;
        } else {
            priority += static_cast<int>(prio_val);
        }
    }
    
    if (consequences.has("add_game_piece")) {
        godot::Array pieces_to_add = consequences["add_game_piece"];
        for (int i = 0; i < pieces_to_add.size(); ++i) {
            GamePiece* piece = godot::Object::cast_to<GamePiece>(pieces_to_add[i]);
            if (piece) add_game_piece(piece);
        }
    }
    
    if (consequences.has("remove_game_piece")) {
        godot::Array pieces_to_remove = consequences["remove_game_piece"];
        for (int i = 0; i < pieces_to_remove.size(); ++i) {
            GamePiece* piece = godot::Object::cast_to<GamePiece>(pieces_to_remove[i]);
            if (piece) remove_game_piece(piece);
        }
    }
    
    if (consequences.has("target_game_piece")) {
        if (sequence_targets.size() > 0) {
            godot::Dictionary tg_dict = consequences["target_game_piece"];
            for (int i = 0; i < sequence_targets.size(); ++i) {
                GamePiece* st = godot::Object::cast_to<GamePiece>(sequence_targets[i]);
                if (st) st->action_consequences(score, tg_dict);
            }
        }
    }
    
    if (consequences.has("game_pieces")) {
        godot::Dictionary gp_dict = consequences["game_pieces"];
        for (int i = 0; i < game_pieces.size(); ++i) {
            GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[i]);
            if (piece) piece->action_consequences(score, gp_dict);
        }
    }
    
    for (int i = 0; i < game_pieces.size(); ++i) {
        GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[i]);
        if (!piece) continue;
        
        godot::String piece_setting = "game_piece_" + piece->get_name();
        if (consequences.has(piece_setting)) {
            godot::Dictionary piece_consequences = consequences[piece_setting];
            piece->action_consequences(score, piece_consequences);
        }
    }
    
    if (consequences.has("append_sequence")) {
        godot::Array app_seq = consequences["append_sequence"];
        for (int i = 0; i < app_seq.size(); ++i) {
            sequence.append(app_seq[i]);
        }
    }
    
    if (consequences.has("replace_sequence")) {
        sequence = consequences["replace_sequence"];
    }
    
    if (consequences.has("force_fail")) {
        fail_action(consequences["force_fail"]);
        return;
    }
    
    if (consequences.has("force_complete")) {
        complete_action(consequences["force_complete"]);
        return;
    }
    
    if (consequences.has("force_interrupt")) {
        interrupt_action();
        return;
    }
}

void GameAgentAction::apply_gameplay_style(const godot::Ref<GameplayStyle>& newStyle) {
    GameEntity::apply_gameplay_style(newStyle);

    if (_resolved_gameplay_style.is_valid()) {
        for (int i = 0; i < game_pieces.size(); ++i) {
            if (GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[i])) {
                piece->apply_gameplay_style(_resolved_gameplay_style);
            }
        }
    }
}

void GameAgentAction::apply_action_value() {
    emit_signal("action_applied", get_current_value());
}

void GameAgentAction::_finalize_current_step() {
    if (current_sequence_id < 0 || current_sequence_id >= sequence.size()) return;
    
    godot::Array step = sequence[current_sequence_id];
    for (int i = 0; i < step.size(); ++i) {
        godot::Variant piece_step_var = step[i];
        if (piece_step_var.get_type() != godot::Variant::DICTIONARY) continue;
        
        godot::Dictionary piece_step = piece_step_var;
        if (!piece_step.has(0) || !piece_step.has("actions")) continue;
        
        int piece_index = piece_step[0];
        if (piece_index < 0 || piece_index >= game_pieces.size()) continue;

        GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[piece_index]);
        if (!piece || (sequence_targets.size() > 0 && !sequence_targets.has(piece))) continue;

        godot::Array actions_array = piece_step["actions"];
        int iter_size = piece_step.size();
        
        for (int aid = 1; aid < iter_size; ++aid) {
            if (aid >= actions_array.size()) break;
            int action_id = actions_array[aid];
            piece->stop_acting(action_id);
        }
    }
}

// Game Piece Functions
godot::TypedArray<godot::String> GameAgentAction::gather_game_piece_titles() const {
    godot::TypedArray<godot::String> names;
    for (int i = 0; i < game_pieces.size(); ++i) {
        if (GamePiece* piece = godot::Object::cast_to<GamePiece>(game_pieces[i])) {
            names.append(piece->get_title());
        }
    }
    return names;
}

int GameAgentAction::add_game_piece(GamePiece* new_game_piece) {
    if (!new_game_piece) return -1;
    int id = get_game_piece_id(new_game_piece);
    if (id < 0) {
        id = game_pieces.size();
        game_pieces.append(new_game_piece);
        if (_resolved_gameplay_style.is_valid()) {
            new_game_piece->apply_gameplay_style(_resolved_gameplay_style);
        }
        emit_signal("game_piece_added", new_game_piece);
    }
    return id;
}

int GameAgentAction::get_game_piece_id(GamePiece* game_piece) const {
    return game_pieces.find(game_piece);
}

bool GameAgentAction::has_game_piece(GamePiece* game_piece) const {
    return get_game_piece_id(game_piece) >= 0;
}

bool GameAgentAction::remove_game_piece(GamePiece* game_piece) {
    int id = get_game_piece_id(game_piece);
    if (id >= 0) return remove_game_piece_at(id);
    return false;
}

bool GameAgentAction::remove_game_piece_at(int game_piece_ID) {
    if (game_piece_ID < 0 || game_piece_ID >= game_pieces.size()) return false;
    GamePiece* game_piece = godot::Object::cast_to<GamePiece>(game_pieces[game_piece_ID]);
    game_pieces.remove_at(game_piece_ID);
    emit_signal("game_piece_removed", game_piece);
    return true;
}

void GameAgentAction::game_process(double delta) {
    GameEntity::game_process(delta);
}

void GameAgentAction::game_process_clear() {
    GameEntity::game_process_clear();
}

} // namespace ideam::godot_ext