--!strict
-- Jun (2159017), spawned in Ice Curse Forest (932000300) on the clear: thanks, back to the Guest House
local iceKnightPq = require("lib/ice_knight_pq")

if user.fieldId ~= iceKnightPq.field.bossRoom then
	npc:sayOk("Now I can go play hide and seek with Von again.")
	return
end

local run = user.partyQuest
if run ~= nil and run.name == iceKnightPq.event and run.state.cleared ~= true then
	npc:sayOk("Please... stop the Ice Knight...")
	return
end

npc:sayNext("Thanks to you, my curse has been lifted. Now I can go play hide and seek with Von again. Let me take you back.")
user:warp(iceKnightPq.field.guestHouse)
