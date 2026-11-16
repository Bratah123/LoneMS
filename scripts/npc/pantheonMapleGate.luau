--!strict
-- Interdimensional Portal (3000012): Kaiser 25766, the Shade's 38030
local pantheon = require("lib/kaiser_pantheon")
local shade = require("lib/shade")

-- 100000000 gm00, where the Interdimensional Portal lands
local kHenesysGate = "gm00"

local theReturn = user:quest(shade.quest.theReturn)
if shade.isShade(user) and theReturn.state == shade.kStarted then
	if npc:askYesNo("Would you like to travel to Maple World?") then
		theReturn:setRecord(shade.clear)
		user:warp(shade.field.henesys, kHenesysGate)
	end
	return
end
pantheon.mapleGate(npc, user)
