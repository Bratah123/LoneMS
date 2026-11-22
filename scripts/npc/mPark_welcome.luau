--!strict
-- Spiegelmann (9071000) in the Monster Park lobby: Monster Park, its tickets, its coins and the Ellin Forest quests
local ellin = require("lib/ellin_forest")
local monsterPark = require("lib/monster_park")

-- Quest.wz 31200 Invitation to Ellin Forest lvmin 95
local kEllinLevel = 95

local function tierLines(): string
	local lines: { string } = {}
	for _, name in monsterPark.tierNames do
		local tier = user:monsterParkTier(name)
		if tier ~= nil then
			table.insert(lines, `#b#t{tier.ticket}##k: Lv. {tier.levelMin}-{tier.levelMax}`)
		end
	end
	return table.concat(lines, "\r\n")
end

local function explainPark()
	local _, limit = user:monsterParkEntries()
	npc:sayNext(
		`Monster Park has three gates, one for each level range. Use the gate for your level and bring the ticket it asks for:\r\n{tierLines()}`
	)
	npc:sayNext(
		"Every course has 6 stages. Defeat every monster in a stage to open the way to the next one, and clear all six within #b20 minutes#k. You can go in alone or with a party of up to 6. Each member needs a ticket of the course's tier."
	)
	npc:sayOk(
		`You may enter #b{limit} times a day#k. And if a #bKeynoceros#k shows up in a stage, defeat it: after the last stage it opens the #bHidden Treasure Vault#k!`
	)
end

local function explainTickets()
	npc:sayNext(
		"Monsters outside the park drop ticket pieces that match their level. Bring #b10 pieces#k to Mary and she'll give you a ticket for them."
	)
	npc:sayOk("Mary also sells a few tickets each day for mesos, if you're in a hurry.")
end

local function explainCoins()
	npc:sayOk(
		`The monsters in my park drop #b#t{monsterPark.coin}#s#k. When one of you picks a coin up, everyone in your party in that stage gets one too. Laku will trade them for something special.`
	)
end

local choices = {
	"What is Monster Park?",
	"How do I get a ticket?",
	"What are the Commemorative Coins for?",
}
if user.level >= kEllinLevel then
	table.insert(choices, "About Ellin Forest")
end
local choice = npc:askMenu(`{monsterPark.text.welcome}\r\n{monsterPark.entriesLine(user)}#b`, choices)
if choice == 0 then
	explainPark()
elseif choice == 1 then
	explainTickets()
elseif choice == 2 then
	explainCoins()
elseif choice == 3 and user.level >= kEllinLevel then
	ellin.talk(npc, user)
end
