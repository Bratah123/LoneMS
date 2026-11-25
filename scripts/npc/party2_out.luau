--!strict
-- Sgt. Anderson (2040047): in every Dimensional Schism stage the way out, in its exit room the way back to the Guest House
local ludibriumPq = require("lib/ludibrium_pq")

if user.fieldId == ludibriumPq.field.exit or user.partyQuest == nil then
	local choice =
		npc:askMenu("Please take care of Alishar, the gatekeeper of this world.", { "Back to the Guest House" })
	if choice == 0 then
		user:warp(ludibriumPq.field.guestHouse)
	end
	return
end

ludibriumPq.askGiveUp(npc, user)
