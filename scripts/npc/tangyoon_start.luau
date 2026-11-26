--!strict
-- Tangyoon (1097000) in Spiegelmann's Guest House: Cooking with Tangyoon, the chef outfit exchange and quests 30100 / 30101
local tangyoon = require("lib/tangyoon")
local partyQuest = require("lib/party_quest")

local certificate = tangyoon.item.certificate
local rules = tangyoon.rules

local kQuestNotStarted = 0

local function enter()
	local result, line = user:checkPartyQuest(tangyoon.event)
	if result == "notLeader" then
		npc:sayOk("Only your party leader may bring the party into my kitchen.")
		return
	end
	if result == "levelTooHigh" or result == "levelTooLow" then
		npc:sayOk(`My kitchen is for cooks of level #b{rules.levelMin} to {rules.levelMax}#k. Everyone in your party here must be in that range.`)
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
	user:createInstance(tangyoon.event, nil, true)
end

local function exchange()
	local held = user:itemCount(certificate)
	local choice = npc:askMenu(
		`My chef clothes go to those who earned them in my kitchen. You hold #b{held}#k #t{certificate}#s.`,
		{
			`#t{tangyoon.item.hat}#: {rules.hatPrice} #t{certificate}#s`,
			`#t{tangyoon.item.outfit}#: {rules.outfitPrice} #t{certificate}#s`,
		}
	)
	local item = if choice == 0 then tangyoon.item.hat elseif choice == 1 then tangyoon.item.outfit else nil
	if item == nil then
		return
	end
	local price = if item == tangyoon.item.hat then rules.hatPrice else rules.outfitPrice
	if user:itemCount(certificate) < price then
		npc:sayOk(`I need #b{price} #t{certificate}#s#k for the #t{item}#.`)
		return
	end
	if not user:exchange({ [certificate] = -price, [item] = 1 }) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	npc:sayOk(`Here is your #t{item}#. You look like a real chef!`)
end

local function explain()
	npc:sayNext(
		`I am Tangyoon, the greatest chef in all of Maple World! I need #b1 to 3 helpers of level {rules.levelMin} to {rules.levelMax}#k to gather the ingredients for my newest dish.`
	)
	npc:sayNext(
		"In my cauldron, your leader chooses the ingredients one by one from my recipe window. Pick the right one and it jumps into the pot; defeat every ingredient that comes out. Watch out for the #bTasteburners#k after the third round: if they are still burning when the cooking ends, the dish is ruined."
	)
	npc:sayOk(
		`Then taste the dish: stop the salt at the right count for #t{tangyoon.item.gourmandPower}#. A perfect dish brings #bMr. Chomps#k, a flawed one the #bTrash Can#k. Defeat it and talk to me for EXP and #t{certificate}#s, {rules.perfectCertificates} for a perfect dish and {rules.certificates} otherwise. You have {math.floor(rules.timeLimit / 60)} minutes, and a party may enter {user:partyQuestLimit(tangyoon.event)} times a day.`
	)
end

local function introQuest(quest: Quest)
	if quest.state == kQuestNotStarted then
		if not npc:askAccept(`Would you like to help me cook? Come with your party of level {rules.levelMin} to {rules.levelMax} adventurers!`) then
			npc:sayOk("Come back when you are hungry for adventure.")
			return
		end
		if quest:start(tangyoon.npc.entry) then
			npc:sayOk("Talk to me again when your party is ready, and I will take you into my kitchen.")
		end
		return
	end
	if quest:complete(tangyoon.npc.entry) then
		npc:sayOk("Wonderful! Now let us get cooking.")
	end
end

local function approvedQuest(quest: Quest)
	if quest.state == kQuestNotStarted then
		if
			not npc:askAccept(
				`Cook #b{tangyoon.perfectDishesNeeded} dishes#k without a single wrong ingredient, so that Mr. Chomps is satisfied, and I will call you a Tangyoon approved cook.`
			)
		then
			return
		end
		if quest:start(tangyoon.npc.entry) then
			npc:sayOk("Show me what you can do in my kitchen!")
		end
		return
	end
	if not quest:canComplete(tangyoon.npc.entry) then
		local done = tonumber(user:quest(tangyoon.quest.perfectCount).record) or 0
		npc:sayOk(`You have cooked #b{done} / {tangyoon.perfectDishesNeeded}#k perfect dishes. Claim your reward from me after each perfect dish.`)
		return
	end
	if not quest:complete(tangyoon.npc.entry) then
		npc:sayOk("Make some room in your Equip inventory first.")
		return
	end
	npc:sayOk(`You are a true cook! Wear the #t{tangyoon.item.medal}# with pride.`)
end

local intro = user:quest(tangyoon.quest.intro)
local approved = user:quest(tangyoon.quest.approved)
local daily = partyQuest.dailyLine(user, tangyoon.event)
local greeting = "Mmm, what should I cook today? I could use a hand in the kitchen..."
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choices = { "Enter Tangyoon's Kitchen", "Trade Chef Certificates", "What is this about?" }
local actions: { () -> () } = { enter, exchange, explain }
local introOpen = (intro.state == kQuestNotStarted and intro:canStart(tangyoon.npc.entry))
	or (intro.state == tangyoon.kQuestStarted and intro:canComplete(tangyoon.npc.entry))
if introOpen then
	table.insert(choices, `#b{intro.name}#k`)
	table.insert(actions, function()
		introQuest(intro)
	end)
end
local approvedOpen = (approved.state == kQuestNotStarted and approved:canStart(tangyoon.npc.entry))
	or approved.state == tangyoon.kQuestStarted
if approvedOpen then
	table.insert(choices, `#b{approved.name}#k`)
	table.insert(actions, function()
		approvedQuest(approved)
	end)
end

local action = actions[npc:askMenu(greeting, choices) + 1]
if action ~= nil then
	action()
end
