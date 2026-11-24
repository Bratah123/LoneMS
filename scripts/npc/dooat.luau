--!strict
-- Duarte (2103013): the way to the Pyramid from the Party Quest Entrance, entry and Emerald exchange in the lobby, give up inside, the way out after
local nettsPyramid = require("lib/netts_pyramid")
local partyQuest = require("lib/party_quest")

local field = nettsPyramid.field
local emerald = nettsPyramid.emerald

local function enter(mode: { event: string, label: string })
	local result = user:checkPartyQuest(mode.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may lead you into the Pyramid.")
		return
	end
	if result ~= "ok" then
		npc:sayOk(partyQuest.refusal(result))
		return
	end
	user:createInstance(mode.event, nil, true)
end

local function exchange()
	local cost = nettsPyramid.emeraldsPerExchange
	local choices: { string } = {}
	for _, offer in nettsPyramid.exchange do
		local suffix = if offer.days ~= nil then ` ({offer.days} days)` else ""
		table.insert(choices, `#t{offer.item}#{suffix}: {cost} #t{emerald}#s`)
	end
	local choice = npc:askMenu(
		`Bring me the Emeralds you won from the Pyramid and I will trade you Nett's treasures. You hold #b{user:itemCount(emerald)}#k #t{emerald}#s.`,
		choices
	)
	local offer = nettsPyramid.exchange[choice + 1]
	if offer == nil then
		return
	end
	if user:itemCount(emerald) < cost then
		npc:sayOk(`I need #b{cost} #t{emerald}#s#k for the #t{offer.item}#.`)
		return
	end
	if not user:exchange({ [emerald] = -cost, [offer.item] = 1 }, nil, offer.days) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	npc:sayOk(`Here is your #t{offer.item}#.`)
end

local function explain()
	npc:sayNext(
		"Nett's Pyramid is overrun. Monsters march on the Obelisk in 20 waves, and every one that reaches it drains its life. Keep it standing until the last wave falls."
	)
	npc:sayOk(
		`Defeat monsters to earn points, then spend them in the shop on the Eyes of the gods. You earn one #t{emerald}# for each wave you clear. Parties of 1 to 4 may enter {user:partyQuestLimit(nettsPyramid.modes.normal.event)} times a day.`
	)
end

local function lobby()
	local daily = partyQuest.dailyLine(user, nettsPyramid.modes.normal.event)
	local greeting = "The Obelisk of Nett's Pyramid is under attack. Will you defend it?"
	if daily ~= "" then
		greeting ..= "\r\n" .. daily
	end
	local choice = npc:askMenu(greeting, {
		`Enter: {nettsPyramid.modes.normal.label}`,
		`Enter: {nettsPyramid.modes.hard.label}`,
		"Exchange Emeralds",
		"What is Nett's Pyramid?",
	})
	if choice == 0 then
		enter(nettsPyramid.modes.normal)
	elseif choice == 1 then
		enter(nettsPyramid.modes.hard)
	elseif choice == 2 then
		exchange()
	elseif choice == 3 then
		explain()
	end
end

local function partyQuestEntrance()
	local choice = npc:askMenu("The Obelisk of Nett's Pyramid is under attack. Will you come and defend it?", {
		"Take me to Nett's Pyramid",
		"Exchange Emeralds",
		"What is Nett's Pyramid?",
	})
	if choice == 0 then
		user:warp(field.lobby)
	elseif choice == 1 then
		exchange()
	elseif choice == 2 then
		explain()
	end
end

local fieldId = user.fieldId
if fieldId == field.lobby then
	lobby()
elseif fieldId == field.partyQuestEntrance then
	partyQuestEntrance()
elseif fieldId == field.exit then
	if user.partyQuest ~= nil then
		partyQuest.askQuit(npc, user, "Well fought. Shall we all return to the Pyramid entrance?")
	elseif npc:askYesNo("Well fought. Shall I take you back to the Pyramid entrance?") then
		user:warp(field.lobby)
	end
elseif fieldId == field.normal or fieldId == field.hard then
	if user.partyQuest ~= nil then
		partyQuest.askQuit(
			npc,
			user,
			"Do you want to give up and leave the Pyramid? Everyone in your party will be warped out and your entry for today stays used."
		)
	elseif npc:askYesNo("Do you want to give up and leave the Pyramid? Your entry for today stays used.") then
		user:warp(field.lobby)
	end
else
	npc:sayOk("The Pyramid's Obelisk must not fall.")
end
