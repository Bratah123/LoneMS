--!strict
local withinReach = math.abs(user.x - reactor.x) <= 150 and math.abs(user.y - reactor.y) <= 100
require("lib/evolving_system").accessDevice(user, withinReach)
