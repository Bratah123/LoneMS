--!strict
-- Chief Stan (1012003), Henesys: the Shade's 38031-38033, then the town menu
if require("lib/shade_maple").npcTalk(npc, user) then
	return
end

npc:sayNext(`Hello, #b{user.name}#k. You look like a level {user.level} adventurer to me.`)

local choice = npc:askMenu("What would you like to know?", {
	"Where am I?",
	"What am I carrying?",
	"Nothing, thanks.",
})

if choice == 0 then
	npc:sayOk(`This is #b{user.field.name}#k.`)
elseif choice == 1 then
	npc:sayOk(`You carry #b{user.money}#k mesos and have {user:freeSlots(2)} free Use slots.`)
end
