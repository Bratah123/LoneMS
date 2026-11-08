--!strict
-- Fenelle (3000001), Great Temple Interior: Maple chain, then Pantheon
local maple = require("lib/kaiser_maple")
local pantheon = require("lib/kaiser_pantheon")

if maple.fenelle(npc, user) then
	return
end
pantheon.fenelle(npc, user)
