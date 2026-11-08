--!strict
-- Kylan (3000003), Great Temple Interior: Maple chain, then Pantheon
local maple = require("lib/kaiser_maple")
local pantheon = require("lib/kaiser_pantheon")

if maple.kylan(npc, user) then
	return
end
pantheon.kylan(npc, user)
