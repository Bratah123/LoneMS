--!strict
-- Beldar (3000002), Pantheon: Maple chain, then 25762
local maple = require("lib/kaiser_maple")
local pantheon = require("lib/kaiser_pantheon")

if maple.beldar(npc, user) then
	return
end
pantheon.beldar(npc, user)
