// StoryClock: is the story running free, or held by a mission or a loading screen? ViceHook's own answer (getFlowState)
// searches the script heaps on the game's script thread on every call: about a quarter of a second of frozen game. Here
// a thread of ours does the searching, slowly, and the script thread only reads one byte. See clock.cpp.
#pragma once
#include "main.h"
#include "log.h"
namespace unbound {
enum class Story { Unknown, Free, Held };
class StoryClock {
public:
    explicit StoryClock(Logger& log) : log_(log) {}
    void start();
    void stop();  // before the module goes: ends the thread
    Story read(unsigned long long now);  // script thread, any frame
    void lookAgain();  // another player character or a loaded game: the old answer may be about a story that is gone
private:
    Story now();
    Logger& log_;
    Story last_ = Story::Unknown;
    unsigned long long at_ = 0, seenAt_ = 0, slowAt_ = 0, programAt_ = 0;
    bool told_ = false, found_ = false;
};
}
