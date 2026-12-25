-- Run with: lua5.1 client/tests/test_geometry.lua
local dir = (arg[0]:match("^(.*)/") or ".") .. "/../addons/Nova/"
local Nova = {}
assert(loadfile(dir .. "MapOverlay.lua"))("Nova", Nova)
local Geo = Nova.Geo

local failures = 0
local function check(condition, name)
    if not condition then
        failures = failures + 1
        print("FAIL: " .. name)
    end
end

local function near(a, b)
    return math.abs(a - b) < 1e-6
end

local function poly(...)
    local v, out = { ... }, {}
    for i = 1, #v, 2 do out[#out + 1] = { x = v[i], y = v[i + 1] } end
    return out
end

local bounds = { left = 1500, right = -500, top = 200, bottom = -1800 }
local fx, fy = Geo.WorldToFraction(bounds, 200, 1500)
check(near(fx, 0) and near(fy, 0), "top left corner")
fx, fy = Geo.WorldToFraction(bounds, -800, 500)
check(near(fx, 0.5) and near(fy, 0.5), "centre")
local x, y = Geo.FractionToWorld(bounds, fx, fy)
check(near(x, -800) and near(y, 500), "inverse")

check(Geo.Round(2.5) == 3 and Geo.Round(-2.5) == -3, "rounding like lround")

local square = poly(0, 0, 20, 0, 20, 20, 0, 20)
check(Geo.Area(square) == 400, "area")
check(Geo.Perimeter(square) == 80, "perimeter")
check(Geo.Contains(square, { x = 10, y = 10 }), "inside")
check(Geo.Contains(square, { x = 0, y = 10 }), "on edge")
check(not Geo.Contains(square, { x = 30, y = 10 }), "outside")
check(Geo.IsSimple(square), "square is simple")

check(Geo.Validate(square) == nil, "valid square")
check(Geo.Validate(poly(0, 0, 20, 0)):find("at least 3"), "too few points")
check(Geo.Validate(poly(0, 0, 20, 20, 20, 0, 0, 20)):find("crosses"), "bow tie")
check(Geo.Validate(poly(0, 0, 40, 0, 20, 0, 20, 20)):find("crosses"), "fold back")
check(Geo.Validate(poly(0, 0, 20, 0, 20, 2, 0, 20)):find("closer"), "short edge")
check(Geo.Validate(poly(0, 0, 9, 0, 9, 9, 0, 9)):find("too small"), "small")
check(Geo.Validate(poly(0, 0, 601, 0, 601, 10, 0, 10)):find("too large"), "wide")
check(Geo.Validate(poly(0, 0, 600, 0, 600, 600, 0, 600)):find("too large"), "big area")
local many = {}
for i = 1, 65 do
    local a = i / 65 * 2 * math.pi
    many[i] = { x = 100 * math.cos(a), y = 100 * math.sin(a) }
end
check(Geo.Validate(many):find("at most 64"), "too many points")

check(Geo.IsValidName("Farm 1"), "name")
check(not Geo.IsValidName("   "), "blank name")
check(not Geo.IsValidName("a|b"), "pipe in name")
check(not Geo.IsValidName("a\nb"), "control byte in name")
check(not Geo.IsValidName(string.rep("a", 61)), "long name")

check(Geo.FormatCorners(poly(1.4, -2.6, 3, 4)) == "1 -3,3 4", "corner format")

local a, b, c, d = Geo.ClipSegment(-10, 5, 30, 5, 0, 0, 20, 20)
check(a == 0 and b == 5 and c == 20 and d == 5, "clip through")
check(Geo.ClipSegment(-10, -10, -1, 30, 0, 0, 20, 20) == nil, "clip outside")
a, b, c, d = Geo.ClipSegment(5, 5, 6, 6, 0, 0, 20, 20)
check(a == 5 and d == 6, "clip inside")

local function filled(strips)
    local area = 0
    for _, s in ipairs(strips) do area = area + (s[3] - s[1]) * (s[4] - s[2]) end
    return area
end

check(near(filled(Geo.FillStrips(square, 3, 0, 0, 100, 100)), 400), "fill square")
check(near(filled(Geo.FillStrips(square, 3, 0, 0, 10, 10)), 100), "fill clipped")
-- U shape: two spans per strip in the upper part.
local u = poly(0, 0, 10, 0, 10, 20, 20, 20, 20, 0, 30, 0, 30, 30, 0, 30)
check(near(filled(Geo.FillStrips(u, 1, 0, 0, 100, 100)), 700), "fill concave")
check(#Geo.FillStrips(poly(0, 0, 1, 1), 1, 0, 0, 10, 10) == 0, "no fill for a line")

do
    local r, g = Geo.LevelColor(10, 10, 20)
    check(r == 0 and g == 1, "lowest level is green")
    r, g = Geo.LevelColor(30, 10, 20)
    check(r == 1 and g == 0, "highest level is red")
    local levels = {}
    for i = 1, 50 do levels[i] = 12 end
    levels[51] = 80
    local low, high = Geo.LevelRange(levels)
    check(low == 12 and high == 12, "strays do not stretch the range")
end

if failures > 0 then
    print(failures .. " failure(s)")
    os.exit(1)
end
print("geometry: all tests passed")
