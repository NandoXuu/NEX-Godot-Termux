#ifndef NEX_RUNNER_H
#define NEX_RUNNER_H
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {
class NEXRunner : public Node {
    GDCLASS(NEXRunner, Node)
    String source_code;
    bool execute_on_ready = false;
protected:
    static void _bind_methods();
    void _notification(int what);
public:
    NEXRunner() = default;
    ~NEXRunner() = default;
    void set_source_code(const String &value);
    String get_source_code() const;
    void set_execute_on_ready(bool value);
    bool get_execute_on_ready() const;
    int execute();
    int execute_text(const String &code);
};
}
#endif
