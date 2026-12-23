// Host tests of the bench console's line (components/bench_console/console_line.h), on the computer with no board: a line
// of up to 159 characters is run as sent; a longer one is dropped whole, never cut, so a cut key is never stored as
// another; the line after a drop starts clean; a return, a newline or both end a line, and an empty one is a line too.
// Build and run: bash tests/host/run.sh console_line

#include <cstdio>
#include <cstring>
#include <string>

#include "../../components/bench_console/console_line.h"

namespace cl = bench_console::console_line;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

// Feeds `text` and the end byte; returns the step at the end, every step before it having been kMore.
cl::Step Send(cl::Line &line, const std::string &text, uint8_t end = '\n')
{
    for (char c : text) {
        if (cl::Feed(line, static_cast<uint8_t>(c)) != cl::Step::kMore) {
            return cl::Step::kLine;  // a line ended inside the text: the caller's check fails on the text
        }
    }
    return cl::Feed(line, end);
}

void TestRoom()
{
    Check(cl::kBytes == 160, "the line holds 159 characters and its zero");
    Check(std::strlen("gemini key ") + 128 <= cl::kBytes - 1, "gemini key and a key of 128 characters fit");
}

void TestRunsAsSent()
{
    cl::Line line;
    Check(Send(line, "help") == cl::Step::kLine && std::strcmp(line.text, "help") == 0, "a short word is run as sent");
    const std::string longest(cl::kBytes - 1, 'k');
    Check(Send(line, longest) == cl::Step::kLine && line.text == longest, "159 characters are run, none cut");
    Check(Send(line, "") == cl::Step::kLine && line.text[0] == '\0', "an empty line is a line, and empty");
    Check(Send(line, "shot", '\r') == cl::Step::kLine && std::strcmp(line.text, "shot") == 0, "a return ends a line");
}

void TestDropsWhole()
{
    cl::Line line;
    Check(Send(line, std::string(cl::kBytes, 'k')) == cl::Step::kDropped, "160 characters are dropped");
    Check(Send(line, std::string(400, 'k')) == cl::Step::kDropped, "400 characters are dropped");
    Check(Send(line, "gemini key " + std::string(160, 'a')) == cl::Step::kDropped,
          "a key cut by the room is dropped, never stored as another");
}

void TestCleanAfterDrop()
{
    cl::Line line;
    Send(line, std::string(200, 'x'));
    Check(Send(line, "key down") == cl::Step::kLine && std::strcmp(line.text, "key down") == 0,
          "the line after a drop is run as sent, with nothing of the dropped one");
    Check(!line.overflow && line.len == 0, "a drop leaves no overflow and no length behind");
}

void TestReturnNewline()
{
    cl::Line line;
    Check(Send(line, "bench", '\r') == cl::Step::kLine, "a return ends the line");
    Check(cl::Feed(line, '\n') == cl::Step::kLine && line.text[0] == '\0',
          "the newline after it is an empty line, which the console ignores");
}

}  // namespace

int main()
{
    TestRoom();
    TestRunsAsSent();
    TestDropsWhole();
    TestCleanAfterDrop();
    TestReturnNewline();
    std::printf("console line: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
