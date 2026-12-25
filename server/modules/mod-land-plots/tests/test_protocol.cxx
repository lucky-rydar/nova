// Standalone test, no server needed: tests/run.sh
#include "NovaProtocol.h"
#include "check.h"

using namespace Nova;

int main()
{
    // Vectors shared with the addon's tests.
    CHECK(Escape("a~b^c%d|e\n") == "a%7Eb%5Ec%25d%7Ce%0A");
    CHECK(Escape("\xC3\xA9") == "%C3%A9");

    CHECK(Unescape("a%7Eb%5Ec%25d%7Ce%0A") == "a~b^c%d|e\n");
    CHECK(Unescape("%C3%A9") == "\xC3\xA9");
    CHECK(!Unescape("%"));
    CHECK(!Unescape("%4"));
    CHECK(!Unescape("%zz"));

    Message const message = { { "PLOT_SAVE", "7", "A ~ ^ | name", "" }, { "1", "2" } };
    std::string const payload = Serialize(message);
    CHECK(payload == "PLOT_SAVE~7~A %7E %5E %7C name~^1~2");
    CHECK(Parse(payload) == message);
    CHECK(!Parse("a~%G1"));

    CHECK(Chunk("abc", 5, 64) == std::vector<std::string>{ "1;5;1;1;abc" });
    CHECK(Chunk("", 10003, 64) == std::vector<std::string>{ "1;3;1;1;" });
    CHECK(Chunk(std::string(MAX_CHUNK * 64, 'x'), 1, 64).size() == 64);
    CHECK(Chunk(std::string(MAX_CHUNK * 64 + 1, 'x'), 1, 64).empty());

    std::string longText;
    for (int i = 0; i < 300; ++i)
        longText += std::to_string(i) + ';';

    std::vector<std::string> const frames = Chunk(longText, 9999, MAX_REQUEST_PARTS);
    CHECK(frames.size() > 2);
    for (std::string const& frame : frames)
        CHECK(frame.size() <= MAX_CHUNK + 16);

    {
        // Any order, duplicates ignored.
        Reassembler reassembler;
        for (std::size_t i = frames.size(); i-- > 1;)
        {
            CHECK(!reassembler.Add(frames[i], 0));
            CHECK(!reassembler.Add(frames[i], 0));
        }

        CHECK(reassembler.Add(frames[0], 100) == longText);
    }

    {
        // Dropped after 30 seconds.
        Reassembler reassembler;
        CHECK(!reassembler.Add("1;1;1;2;a", 0));
        CHECK(!reassembler.Add("1;1;2;2;b", TIMEOUT_MS));
        CHECK(reassembler.Add("1;1;1;2;a", TIMEOUT_MS + 1) == "ab");
    }

    {
        // A reused id starts over.
        Reassembler reassembler;
        CHECK(!reassembler.Add("1;1;1;2;old", 0));
        CHECK(!reassembler.Add("1;1;1;2;new", 1));
        CHECK(reassembler.Add("1;1;2;2;!", 2) == "new!");
        CHECK(!reassembler.Add("1;2;1;3;a", 3));
        CHECK(!reassembler.Add("1;2;1;2;b", 4));
        CHECK(reassembler.Add("1;2;2;2;c", 5) == "bc");
    }

    {
        // Only the newest incomplete messages are kept.
        Reassembler reassembler;
        for (std::size_t id = 0; id <= MAX_PENDING; ++id)
            CHECK(!reassembler.Add("1;" + std::to_string(id) + ";1;2;a", id));

        CHECK(reassembler.Add("1;1;2;2;b", 20) == "ab");
        CHECK(!reassembler.Add("1;0;2;2;b", 20));
    }

    Reassembler reassembler;
    for (char const* bad : { "", "1", "2;1;1;1;a", "1;1;0;1;a", "1;1;2;1;a", "1;1;1;65;a", "1;1;1;0;a",
        "1;x;1;1;a", "1;-1;1;1;a", "1;12345;1;1;a", "1;1;1;1", "1;1;1;1;a\n" })
        CHECK(!reassembler.Add(bad, 0));

    CHECK(!reassembler.Add("1;1;1;1;" + std::string(MAX_CHUNK + 1, 'a'), 0));
    CHECK(reassembler.Add("1;1;1;1;a;b", 0) == "a;b");

    return Report("protocol");
}
