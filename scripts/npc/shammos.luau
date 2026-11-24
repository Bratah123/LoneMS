--!strict
-- Shammos (2022005), Ice Ravine Entrance (921120000): PQ start, Empty Bottle, Mark exchange and leave
local partyQuest = require("lib/party_quest")
local shammos = require("lib/shammos")

local function giveBottle()
	local bottle = shammos.item.emptyBottle
	if user:hasItem(bottle) then
		npc:sayOk(`You already have an #t{bottle}#. Climb the Ice Cliff through the portal on the right to fill it.`)
		return
	end
	if not user:gainItem(bottle, 1) then
		npc:sayOk("Make some room in your Etc inventory first.")
		return
	end
	npc:sayOk(
		`Take this #t{bottle}# up the Ice Cliff through the portal on the right and fill it with #t{shammos.item.glacialWater}#.`
	)
end

local daily = partyQuest.dailyLine(user, shammos.event)
local greeting = "We are at the entrance to the Ice Ravine. Are you ready to escort me to the seal of Rex?"
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(greeting, {
	"Enter Resurrection of the Hoblin King",
	"Get an Empty Bottle for Ancient Glacial Water",
	"Exchange Hobb Warrior Marks",
	"What is this place?",
	"Take me back to the Guest House",
})
if choice == 0 then
	shammos.enter(npc, user)
elseif choice == 1 then
	giveBottle()
elseif choice == 2 then
	shammos.exchange(npc, user)
elseif choice == 3 then
	shammos.explain(npc, user)
elseif choice == 4 then
	user:warp(shammos.field.guestHouse)
end
