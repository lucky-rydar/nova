-- Plain Lua 5.1 tests of addons/Nova/Protocol.lua. Run from anywhere: lua5.1 test_protocol.lua
local here = (arg[0]:match("^(.*)/") or ".")
local Nova = {}
assert(loadfile(here .. "/../addons/Nova/Protocol.lua"))("Nova", Nova)
local P = Nova.Protocol

local checks, failures = 0, 0
local function eq(actual, expected, what)
    checks = checks + 1
    if actual ~= expected then
        failures = failures + 1
        print(string.format("FAIL %s: expected %q, got %q", what, tostring(expected), tostring(actual)))
    end
end

-- Vectors shared with the C++ tests
eq(P.escape("a~b^c%d|e\n"), "a%7Eb%5Ec%25d%7Ce%0A", "escape vector")
eq(P.escape("\195\169"), "%C3%A9", "escape utf-8")
eq(P.unescape("a%7Eb%5Ec%25d%7Ce%0A"), "a~b^c%d|e\n", "unescape vector")

-- Every byte survives and the result is printable ASCII
local bytes = {}
for i = 0, 255 do bytes[#bytes + 1] = string.char(i) end
local all = table.concat(bytes)
local escaped = P.escape(all)
eq(P.unescape(escaped), all, "all bytes round trip")
eq(escaped:find("[^\32-\126]"), nil, "printable only")
eq(escaped:find("[~^|]"), nil, "no separators")

-- Records, including empty fields
local records = P.decode(P.encode({ { "PLOTS", 7, "ok", "" }, { 1, "A~B^C", "", -5 } }))
eq(#records, 2, "record count")
eq(#records[1], 4, "field count")
eq(records[1][4], "", "trailing empty field")
eq(records[2][2], "A~B^C", "field with separators")
eq(records[2][3], "", "empty field")
eq(records[2][4], "-5", "number field")

-- Chunking and reassembly
local function roundTrip(length, reverse)
    local payload = string.rep("0123456789;", math.ceil(length / 11)):sub(1, length)
    local frames = P.split(payload, 42, P.MAX_SERVER_PARTS)
    eq(#frames, math.max(1, math.ceil(length / 220)), "frame count " .. length)
    local assembler, result = P.newAssembler(), nil
    for i = 1, #frames do
        local index = reverse and (#frames - i + 1) or i
        eq(#frames[index] <= 255 - 5, true, "frame fits an addon message")
        local done = assembler:feed(frames[index], 0)
        if i < #frames then
            eq(done, nil, "incomplete " .. length)
            eq(assembler:feed(frames[index], 0), nil, "duplicate ignored")
        else
            result = done
        end
    end
    eq(result, payload, "round trip " .. length)
end

for _, length in ipairs({ 1, 219, 220, 221, 440, 441, 5000 }) do
    roundTrip(length, false)
    roundTrip(length, true)
end

eq(P.split(string.rep("x", 220 * 64), 0) ~= nil, true, "64 parts allowed")
eq(P.split(string.rep("x", 220 * 64 + 1), 0), nil, "65 parts refused")
eq(P.split("abc", 9999)[1], "1;9999;1;1;abc", "frame format")

-- Interleaved messages
local a = P.split(string.rep("a", 300), 1)
local b = P.split(string.rep("b", 300), 2)
local assembler = P.newAssembler()
eq(assembler:feed(a[1], 0), nil, "a1")
eq(assembler:feed(b[1], 0), nil, "b1")
eq(assembler:feed(a[2], 1), string.rep("a", 300), "a done")
eq(assembler:feed(b[2], 1), string.rep("b", 300), "b done")

-- Timeout
assembler = P.newAssembler()
assembler:feed(a[1], 0)
eq(assembler:feed(a[2], 31), nil, "stale message dropped")

-- Ignored frames
for _, frame in ipairs({ "", "x", "2;1;1;1;a", "1;10000;1;1;a", "1;1;0;1;a", "1;1;2;1;a", "1;1;1;0;a",
    "1;1;1;1001;a", "1;a;1;1;a", "1;1;1;1;" .. string.rep("x", 221) }) do
    eq(P.newAssembler():feed(frame, 0), nil, "ignored " .. frame:sub(1, 20))
end

print(string.format("%d checks, %d failures", checks, failures))
os.exit(failures == 0 and 0 or 1)
