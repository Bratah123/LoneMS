--!strict
-- Guon (2094000) in Spiegelmann's Guest House: the Lord Pirate party quest, its hat exchange and what it is
local lordPirate = require("lib/lord_pirate")
local partyQuest = require("lib/party_quest")

local fragment = lordPirate.item.hatFragment

local function enter()
	local result = user:checkPartyQuest(lordPirate.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may speak to me about the rescue.")
		return
	end
	if result ~= "ok" then
		npc:sayOk(partyQuest.refusal(result))
		return
	end
	user:createInstance(lordPirate.event, nil, true)
end

local function hatChoice(step: { hat: number, from: number?, fragments: number }): string
	if step.from ~= nil then
		return `#t{step.hat}#: a #t{step.from}# and {step.fragments} #t{fragment}#s`
	end
	return `#t{step.hat}#: {step.fragments} #t{fragment}#s`
end

local function exchange()
	local choices: { string } = {}
	for _, step in lordPirate.hats do
		table.insert(choices, hatChoice(step))
	end
	local choice = npc:askMenu(
		`Lord Pirate's hat was torn to pieces in the fight. Bring me its fragments and I will stitch you one. You hold #b{user:itemCount(fragment)}#k #t{fragment}#s.`,
		choices
	)
	local step = lordPirate.hats[choice + 1]
	if step == nil then
		return
	end
	if user:itemCount(fragment) < step.fragments then
		npc:sayOk(`I need #b{step.fragments} #t{fragment}#s#k for the #t{step.hat}#.`)
		return
	end
	local from = step.from
	if from ~= nil and not user:hasItem(from) then
		npc:sayOk(`Bring me your #t{from}# first. I cannot take one you are wearing, so keep it in your Equip inventory.`)
		return
	end
	local items: { [number]: number } = { [fragment] = -step.fragments, [step.hat] = 1 }
	if from ~= nil then
		items[from] = -1
	end
	if not user:exchange(items) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	npc:sayOk(`Here is your #t{step.hat}#. Wear it with pride!`)
end

local function explain()
	npc:sayNext(
		"Lord Pirate has taken over a pirate ship and holds Wu Yang of the Bellflowers captive on it. I need a party of #b3 to 6 adventurers of level 100 or above#k to board the ship and free him."
	)
	npc:sayOk(
		`Fight through the deck, bring me the pirates' marks, seal the doors that power the ship and defeat Lord Pirate. If you find his chest keys, open his chests on the way, but he will not like it. A party may enter {user:partyQuestLimit(lordPirate.event)} times a day.`
	)
end

local daily = partyQuest.dailyLine(user, lordPirate.event)
local greeting = "Wu Yang is still on Lord Pirate's ship. Will you help me rescue him?"
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end
local choice = npc:askMenu(
	greeting,
	{ "Enter the Lord Pirate PQ", "Exchange Lord Pirate Hat Fragments", "What is this place?" }
)
if choice == 0 then
	enter()
elseif choice == 1 then
	exchange()
elseif choice == 2 then
	explain()
end
