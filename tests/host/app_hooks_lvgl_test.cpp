// Host test of app_hooks' two extension points a feature adds for FolloUp's Home (components/app_hooks): the home-entered steps, which
// the root screen's OnEnter runs in registration order, and the console words, run by the first that the line starts with, given the rest
// of the line — a word followed by a space or the line's end, never a longer word that merely begins with it. The tables are fixed-size:
// one past full is dropped; none registers after Seal(). It needs only app_hooks.cpp and the stand-in for esp_log.
// host-sources: components/app_hooks/app_hooks.cpp
// Build and run: bash tests/host/run.sh app_hooks

#include <cstdio>
#include <cstring>
#include <string>

#include "app_hooks.h"

namespace {
int s_failures = 0, s_checks = 0;
int s_entered = 0, s_order = 0, s_first_at = 0, s_second_at = 0;
std::string s_arg = "(none)";
int s_ran = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

void First() { ++s_entered; s_first_at = ++s_order; }
void Second() { ++s_entered; s_second_at = ++s_order; }
void Mock(const char *arg) { ++s_ran; s_arg = arg != nullptr ? arg : "(none)"; }
void Other(const char *) {}
}  // namespace

int main()
{
    app_hooks::OnHomeEntered(First);
    app_hooks::OnHomeEntered(Second);
    app_hooks::OnHomeEntered(nullptr);  // refused
    app_hooks::OnConsoleWord("mock", Mock);
    app_hooks::OnConsoleWord("mockery", Other);
    app_hooks::OnConsoleWord("", Other);  // no word: refused
    Check(app_hooks::ConsoleWordCount() == 2, "two words registered, the empty one refused");
    Check(std::strcmp(app_hooks::ConsoleWord(0), "mock") == 0 && app_hooks::ConsoleWord(5) == nullptr, "the words are listed in order, and past the last is nullptr");
    app_hooks::Seal();
    app_hooks::OnHomeEntered(Second);  // after Seal: ignored
    app_hooks::OnConsoleWord("late", Other);
    Check(app_hooks::ConsoleWordCount() == 2, "a word registered after Seal is ignored");

    app_hooks::EnterHome();
    Check(s_entered == 2 && s_first_at == 1 && s_second_at == 2, "each home-entered step runs once, in registration order");
    app_hooks::EnterHome();
    Check(s_entered == 4, "and again on every entry");

    Check(app_hooks::RunConsoleWord("mock p1") && s_ran == 1 && s_arg == "p1", "a line that starts with a word runs it with the rest of the line");
    Check(app_hooks::RunConsoleWord("mock") && s_ran == 2 && s_arg == "(none)", "the word alone runs it with no argument");
    Check(app_hooks::RunConsoleWord("mock ") && s_arg == "(none)", "the word and a space is no argument either");
    s_ran = 0;
    Check(!app_hooks::RunConsoleWord("moc") && !app_hooks::RunConsoleWord("bench") && s_ran == 0, "an unknown word, or a shorter one, runs nothing");
    Check(!app_hooks::RunConsoleWord("mocking") && s_ran == 0, "a longer word that begins with a registered one is not that word");
    Check(!app_hooks::RunConsoleWord(""), "an empty line is no word");

    std::printf("app_hooks: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
