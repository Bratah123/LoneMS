--!strict
-- Dolphin (9020003), in Spiegelmann's Guest House and at Forked Road: Dangerous Sea: Kenta in Danger and its goggles exchange
local kenta = require("lib/kenta")
local partyQuest = require("lib/party_quest")

local scale = kenta.item.pianusScale
local goggles = kenta.item.goggles

local function enter()
	local result, line = user:checkPartyQuest(kenta.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may ask me to take the party down to Kenta.")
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
	user:createInstance(kenta.event, nil, true)
end

local function exchange()
	local held = user:itemCount(scale)
	if
		not npc:askYesNo(
			`Kenta pays for his research with #t{goggles}#. Bring me #b{kenta.gogglesPrice} #t{scale}#s#k and they are yours. You hold #b{held}#k. Shall we trade?`
		)
	then
		return
	end
	if user:itemCount(scale) < kenta.gogglesPrice then
		npc:sayOk(`I need #b{kenta.gogglesPrice} #t{scale}#s#k for the #t{goggles}#.`)
		return
	end
	if not user:exchange({ [scale] = -kenta.gogglesPrice, [goggles] = 1 }) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	user:quest(kenta.pquest):setEx(kenta.recordHave, "1")
	npc:sayOk(`Here are your #t{goggles}#. Kenta says thank you!`)
end

local function explain()
	npc:sayNext(
		"Kenta went down into the Dangerous Sea to study the creatures there, and now they are attacking him! I need a party of #b2 to 6 adventurers of level 140 or above#k to bring him back."
	)
	npc:sayOk(
		`Defeat the monsters around him, bring him #b20 Air Bubbles#k before he drowns, protect him for #b3 minutes#k in the cave and defeat both #bPianus#k, all within 20 minutes. Each Pianus leaves a #t{scale}# for everyone, and I trade #t{goggles}# for {kenta.gogglesPrice} of them. A party may enter {user:partyQuestLimit(kenta.event)} times a day.`
	)
end

local inExit = user.fieldId == kenta.field.exit
local daily = partyQuest.dailyLine(user, kenta.event)
local greeting = "Please work with your party members to help Kenta..."
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end
local choices = { "Enter Kenta in Danger", "Exchange Pianus Scales", "What is this about?" }
if inExit then
	table.insert(choices, "Take me back to the Guest House")
end

local choice = npc:askMenu(greeting, choices)
if choice == 0 then
	enter()
elseif choice == 1 then
	exchange()
elseif choice == 2 then
	explain()
elseif choice == 3 and inExit then
	user:warp(kenta.field.guestHouse)
end
