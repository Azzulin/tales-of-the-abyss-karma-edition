#pragma once
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

class PS2Runtime;

// New events in the game's own maps (docs/fork/script-events.md).
//
// The scenes of the game are functions in each map's script (SB7), run by its interpreter. This writes more of them, in the same
// instructions and with the same commands (dialogue boxes, characters, cameras, music), and adds them to a map's script as the
// game takes it in: a longer copy in the extended RAM, with the original in front, untouched. The game then runs both alike.
// USA release only.
namespace toa::script_events
{
struct Instruction
{
    uint32_t op = 0u, a = 0u, b = 0u, c = 0u;
};
struct Text // of a constant: where it is pushed
{
    size_t at = 0u;
    std::string text;
};
struct Value // an expression: the instructions that leave one value on the stack
{
    std::vector<Instruction> code;
    std::vector<Text> texts;
    Value() = default;
    Value(int32_t v) : code{{2u, 1u, static_cast<uint32_t>(v), 2u}} {}
    Value(uint32_t v) : Value(static_cast<int32_t>(v)) {}
    Value(double v);
    Value(const char *text); // \f: the next page of a dialogue box
};
Value variable(uint32_t number);                                    // of the scripts' shared ones
Value command(uint32_t op, std::initializer_list<Value> arguments); // one of the game's (0x3ED and up)
Value library(uint32_t function, std::initializer_list<Value> arguments = {}); // functions 0 to 221 are the same in every map
Value same(const Value &a, const Value &b);
Value less(const Value &a, const Value &b);

class Function
{
public:
    void run(const Value &v); // a statement
    void command(uint32_t op, std::initializer_list<Value> arguments) { run(script_events::command(op, arguments)); }
    void library(uint32_t function, std::initializer_list<Value> arguments = {}) { run(script_events::library(function, arguments)); }
    void set(uint32_t variable, const Value &v);
    void when(const Value &condition, const std::function<void()> &then);
    void include(const Function &other); // its statements here (its jumps moved with it), without its return

    std::vector<Instruction> code; // without the final return
    std::vector<Text> texts;
};

enum Trigger : uint32_t { Talk = 1u, Examine = 2u, Area = 3u };
struct Events // what is added to one map
{
    std::string name; // for the log
    // The script it is written for, as its header says; another one (another release, a changed disc) is left alone.
    uint32_t functions = 0u, codeSize = 0u, textSize = 0u;
    // A function of the map that does nothing and is called once as the map is entered: it now runs this instead.
    uint32_t entered = 0u;
    Function onEnter;
    // Optional: a function of the map that does nothing and is called by the main function's loop, once a frame while the map is up.
    // It runs this instead: what goes on after a battle the port started from the field (no map is entered again after one).
    uint32_t looped = 0u;
    Function onLoop;
    struct Triggered
    {
        Trigger trigger = Talk;
        uint32_t id = 0u;
        Function function;
    };
    std::vector<Triggered> triggered;
};
void add(Events events); // before the game runs

void install(PS2Runtime &runtime);
} // namespace toa::script_events
