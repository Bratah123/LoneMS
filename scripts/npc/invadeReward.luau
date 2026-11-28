--!strict
-- Blundell (2230002, Npc.wz script invadeReward), public Northern Barracks: Kritias Invasion entry, the stones a run settled and the Hekaton squads
local hekaton = require("lib/hekaton")
local kritiasInvasion = require("lib/kritias_invasion")
local partyQuest = require("lib/party_quest")

local kCompleted = 2

local function enter()
	if user:questState(kritiasInvasion.rules.storyQuest) ~= kCompleted then
		npc:sayOk("Only those who have seen Kritias through its darkest hour may join the defense. Finish helping the kingdom first.")
		return
	end
	local daily = partyQuest.dailyLine(user, kritiasInvasion.event)
	local intro = "The invaders are pouring through the forests again. Bring a party of level 220 or higher and drive them back within 30 minutes. Each of you has ten lives in there."
	if daily ~= "" then
		intro ..= `\r\n\r\n#b{daily}#k`
	end
	if not npc:askYesNo(`{intro}\r\n\r\nShall I send your party in?`) then
		return
	end
	partyQuest.start(npc, user, kritiasInvasion.event)
end

local function redeem()
	local pending = kritiasInvasion.pendingStones(user)
	if pending <= 0 then
		npc:sayOk("I have no Anti-magic Stones set aside for you. Fight off the invasion and I will keep what you earn.")
		return
	end
	local fit = kritiasInvasion.fittingStones(user, pending)
	if fit <= 0 then
		npc:sayOk(`I am keeping #b{pending}#k #t{kritiasInvasion.item.antiMagicStone}# for you, but your Etc inventory has no room. Make some space and come back.`)
		return
	end
	local count = pending
	if fit < pending then
		count = npc:askNumber(
			`I am keeping #b{pending}#k #t{kritiasInvasion.item.antiMagicStone}# for you, but only #b{fit}#k fit in your Etc inventory right now. How many will you take? The rest stays with me.`,
			fit,
			1,
			fit
		)
	elseif not npc:askYesNo(`I am keeping #b{pending}#k #t{kritiasInvasion.item.antiMagicStone}# for you. Take them now?`) then
		return
	end
	if not kritiasInvasion.claim(user, count) then
		npc:sayOk("Something changed while we talked. Speak to me again and I will check what I am keeping for you.")
		return
	end
	local left = kritiasInvasion.pendingStones(user)
	local rest = if left > 0 then ` I am still keeping #b{left}#k for you.` else ""
	npc:sayOk(`Here are #b{count}#k #t{kritiasInvasion.item.antiMagicStone}#.{rest}`)
end

local choice = npc:askMenu("The kingdom thanks you for standing with us. What do you need?", {
	"Enter Kritias Invasion",
	"Redeem Kritias kills for Anti-magic Stones",
	"Challenge Hekaton",
})
if choice == 0 then
	enter()
elseif choice == 1 then
	redeem()
elseif choice == 2 then
	hekaton.talkJoin(npc, user)
end
