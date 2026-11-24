--!strict
-- Runs for every NPC that has no script of its own

if user.partyQuest ~= nil then
	require("lib/party_quest").askQuit(npc, user)
	return
end

npc:sayOk(`This NPC is not implemented yet.\r\n\r\nNPC id: #b{npc.id}#k\r\nAdd #bscripts/npc/{npc.id}.luau#k to give it a script.`)
