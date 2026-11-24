--!strict
-- Ellin (2133000) in Spiegelmann's Guest House (910002010) and Ellin Forest (300030010): PQ entry, earring exchange and Ellin Forest quests
local ellin = require("lib/ellin_forest")
local partyQuest = require("lib/party_quest")
local poisonHaze = require("lib/poison_haze")

local fragment = poisonHaze.item.altaireFragment
local rules = poisonHaze.rules

local function enter()
	local result = user:checkPartyQuest(poisonHaze.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may speak to me about entering the forest.")
		return
	end
	if result ~= "ok" then
		npc:sayOk(partyQuest.refusal(result))
		return
	end
	user:createInstance(poisonHaze.event, nil, true)
end

local function earringChoice(step: poisonHaze.EarringStep): string
	if step.from ~= nil then
		return `#t{step.item}#: a #t{step.from}# and {step.fragments} #t{fragment}#s`
	end
	return `#t{step.item}#: {step.fragments} #t{fragment}#s`
end

local function exchange()
	local choices: { string } = {}
	for _, step in poisonHaze.earrings do
		table.insert(choices, earringChoice(step))
	end
	local choice = npc:askMenu(
		`Bring me #t{fragment}#s from the Forest of Poison Haze and I will craft Altaire Earrings for you. You hold #b{user:itemCount(fragment)}#k #t{fragment}#s.`,
		choices
	)
	local step = poisonHaze.earrings[choice + 1]
	if step == nil then
		return
	end
	if user:itemCount(fragment) < step.fragments then
		npc:sayOk(`I need #b{step.fragments} #t{fragment}#s#k for the #t{step.item}#.`)
		return
	end
	local from = step.from
	if from ~= nil and not user:hasItem(from) then
		npc:sayOk(`Bring me your #t{from}# first. I cannot take one you are wearing, so keep it in your Equip inventory.`)
		return
	end
	local items: { [number]: number } = { [fragment] = -step.fragments, [step.item] = 1 }
	if from ~= nil then
		items[from] = -1
	end
	if not user:exchange(items) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	npc:sayOk(`Here is your #t{step.item}#. Wear it well!`)
end

local function explain()
	npc:sayNext(
		`A creeping poison haze has corrupted the western forest. I need a party of #b{rules.memberMin} to {rules.memberMax} adventurers of level {rules.levelMin} or above#k to push through and cleanse it.`
	)
	npc:sayOk(
		`Clear the poisoned trees, purify poison to dissolve the spine, find me in the haze maze, capture weakened Sprights with Purification Marbles, recover the Purple Stone of Magic, and defeat the Poison Golem. A party may enter {user:partyQuestLimit(poisonHaze.event)} times a day.`
	)
end

local daily = partyQuest.dailyLine(user, poisonHaze.event)
local greeting = "The poison haze is spreading through the forest. Will you help me stop it?"
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end
local choices = {
	"Enter the Forest of Poison Haze",
	"Exchange Altaire Fragments",
	"What is this place?",
}
local hasQuestTalk = ellin.hasTalk(npc, user)
if hasQuestTalk then
	table.insert(choices, "Ellin Forest")
end

local choice = npc:askMenu(greeting, choices)
if choice == 0 then
	enter()
elseif choice == 1 then
	exchange()
elseif choice == 2 then
	explain()
elseif choice == 3 and hasQuestTalk then
	ellin.npcTalk(npc, user)
end
