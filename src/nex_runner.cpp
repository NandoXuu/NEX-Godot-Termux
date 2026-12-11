#include "nex_runner.h"
#include "nex_runtime.h"
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

void NEXRunner::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_source_code", "value"), &NEXRunner::set_source_code);
    ClassDB::bind_method(D_METHOD("get_source_code"), &NEXRunner::get_source_code);
    ClassDB::bind_method(D_METHOD("set_execute_on_ready", "value"), &NEXRunner::set_execute_on_ready);
    ClassDB::bind_method(D_METHOD("get_execute_on_ready"), &NEXRunner::get_execute_on_ready);
    ClassDB::bind_method(D_METHOD("execute"), &NEXRunner::execute);
    ClassDB::bind_method(D_METHOD("execute_text", "code"), &NEXRunner::execute_text);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "source_code", PROPERTY_HINT_MULTILINE_TEXT), "set_source_code", "get_source_code");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "execute_on_ready"), "set_execute_on_ready", "get_execute_on_ready");
}

void NEXRunner::set_source_code(const String &value) { source_code = value; }
String NEXRunner::get_source_code() const { return source_code; }
void NEXRunner::set_execute_on_ready(bool value) { execute_on_ready = value; }
bool NEXRunner::get_execute_on_ready() const { return execute_on_ready; }

void NEXRunner::_notification(int what) {
    if (what == NOTIFICATION_READY && execute_on_ready) execute();
}

int NEXRunner::execute() { return execute_text(source_code); }

int NEXRunner::execute_text(const String &code) {
    CharString utf8 = code.utf8();
    const int result = nex_execute_source(utf8.get_data());
    if (result != 0) UtilityFunctions::push_error("NEX: falha ao interpretar o código. Consulte o console.");
    return result;
}
