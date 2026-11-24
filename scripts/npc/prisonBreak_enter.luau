--!strict
-- Jenn (9020005), in Spiegelmann's Guest House and at Hidden Tower Entrance: the Escape party quest and its belt exchange
local escape = require("lib/escape")
local partyQuest = require("lib/party_quest")

local guardKey = escape.item.guardKey

local function enter()
	local result, line = user:checkPartyQuest(escape.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may ask me to lead the way into the Hidden Tower.")
		return
	end
	if result == "memberRule" and type(line) == "string" then
		npc:sayOk(line)
		return
	end
	if result ~= "ok" then
		npc:sayOk(partyQuest.refusal(result))
		return
	end
	user:createInstance(escape.event, nil, true)
end

local function exchange()
	local choices: { string } = {}
	for _, belt in escape.belts do
		table.insert(choices, `#t{belt}#`)
	end
	local choice = npc:askMenu(
		`Bring me #b{escape.beltPrice} #t{guardKey}#s#k and I will trade you a belt the guards left behind. You hold #b{user:itemCount(guardKey)}#k.#b`,
		choices
	)
	local belt = escape.belts[choice + 1]
	if belt == nil then
		return
	end
	if user:itemCount(guardKey) < escape.beltPrice then
		npc:sayOk(`I need #b{escape.beltPrice} #t{guardKey}#s#k for the #t{belt}#.`)
		return
	end
	if not user:exchange({ [guardKey] = -escape.beltPrice, [belt] = 1 }) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	user:quest(escape.pquest):setEx(escape.recordHave, "1")
	npc:sayOk(`Here is your #t{belt}#. Take good care of it.`)
end

local function explain()
	npc:sayNext(
		"The Lion King's guards lock up every explorer they catch in the Aerial Prison, at the top of the Hidden Tower. I need a party of #b3 to 6 adventurers of level 120 or above#k to get them out."
	)
	npc:sayOk(
		`Climb past the traps, defeat the guards, find your way through the Dark Tower maze, open the four prison doors with Prison Keys and defeat Prison Guard Ani, all within 20 minutes. Each of you gets a #t{guardKey}#, and I trade a belt for {escape.beltPrice} of them. A party may enter {user:partyQuestLimit(escape.event)} times a day.`
	)
end

if escape.isEntryField(user.fieldId) then
	local daily = partyQuest.dailyLine(user, escape.event)
	local greeting = "Truth is, I wish I could just run away... But I must help the people trapped inside the castle."
	if daily ~= "" then
		greeting ..= "\r\n" .. daily
	end
	local choice = npc:askMenu(greeting, { "Enter the Escape PQ", "Exchange Prison Guard Keys", "What is this place?" })
	if choice == 0 then
		enter()
	elseif choice == 1 then
		exchange()
	elseif choice == 2 then
		explain()
	end
	return
end

local choice = npc:askMenu(
	"You made it out! Thank you for freeing the prisoners.",
	{ "Exchange Prison Guard Keys", "Take me back to the Guest House" }
)
if choice == 0 then
	exchange()
elseif choice == 1 then
	user:warp(escape.field.guestHouse)
end
