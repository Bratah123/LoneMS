--!strict

local travel = require("lib/eunice_travel")
local services = require("lib/quick_move_services")

local function unavailable(speaker: Npc)
	speaker:sayOk("This service is currently unavailable.")
end

local function lilin(speaker: Npc)
	local category = speaker:askMenu(`Hi, I like #rCash#k. Maybe you could trade me some of your #r{user.maplePoint} Cash#k? I have lots of great items.\r\n#b`, {
		"Cubes", "Scrolls", "Scrolling Tools", "Game-enhancing", "Hired Merchants", "ETC", "Messaging",
	})
	if category == 2 then
		speaker:askMenu("Which item would you like?\r\n#b", {
			"#i2532000##t2532000# #r(25000 Cash)#b",
			"#i5610000##t5610000# #r(5000 Cash)#b",
			"#i5610001##t5610001# #r(6000 Cash)#b",
			"#i5640000##t5640000# #r(40000 Cash)#b",
			"#i2531000##t2531000# #r(50000 Cash)#b",
			"#i2530000##t2530000# #r(17500 Cash)#b",
		})
	end
	unavailable(speaker)
end

local function purchases()
	local choice = npc:askMenu("#b", {
		"Shop (mesos)",
		"Talk to Agent W (donation points)",
		"Talk to Lilin (Cash)",
		"Talk to Cygnus (Vote Points)",
		"Buy item buffs (mesos)",
		"Buy mastery books (mesos)",
		"Talk to Bo (Nebulites)",
		"Talk to Vega (scrolls)",
		"Talk to Fredrick(shop)",
	})
	if choice == 1 then
		services.open(npc:speaker(9000032), user)
	elseif choice == 2 then
		lilin(npc:speaker(1201000))
	elseif choice == 3 then
		npc:speaker(1101000):sayOk("The #bVote Point#k shop is currently unavailable.")
	elseif choice == 6 then
		services.open(npc:speaker(9201182), user)
	elseif choice == 7 then
		services.open(npc:speaker(2041016), user)
	elseif choice == 8 then
		if user.fieldId == 910000000 then
			npc:speaker(9030000):openStoreBank()
		else
			npc:sayOk("Fredrick's Store Bank is in the #bFree Market Entrance#k.")
		end
	else
		unavailable(npc)
	end
end

local function rankings()
	local rock = npc:speaker(9040004)
	local choice = rock:askMenu("#b", {
		"Player Rankings (by Name)",
		"Player Rankings (by Rank)",
		"Fame Rankings (by Name)",
		"Fame Rankings (by Rank)",
		"Guild Rankings (by GP)",
		"Alliance Rankings (by Total GP)",
		"View speed runs and boss cooldowns",
	})
	if choice ~= 4 or not user:showGuildRanking() then
		unavailable(rock)
	end
end

local choice = npc:askMenu(`Hello #r{user.name}#k! How can I help you today?\r\n#b`, {
	"I want to go somewhere",
	"I want to buy something",
	"Trade Golden Maple Leaf",
	"Vote in-game",
	"View achievements",
	"View rankings and speed runs",
})
if choice == 0 then
	travel.travel(user, npc)
elseif choice == 1 then
	purchases()
elseif choice == 2 then
	npc:askMenu("#b", {
		"Trade a Golden Maple Leaf for mesos",
		"Trade mesos for a Golden Maple Leaf",
		"Trade Maple Leaf Gold for Cash",
		"Trade Cash for a Maple Leaf Gold",
	})
	unavailable(npc)
elseif choice == 3 then
	npc:askMenu("Vote for a site!\r\n#b", { "Vote on Site #1", "Vote on Site #2" })
	unavailable(npc)
elseif choice == 5 then
	rankings()
else
	unavailable(npc)
end
