--!strict

local lilin = require("lib/eunice/lilin")
local cygnus = require("lib/eunice/cygnus")
local itemBuffs = require("lib/eunice/item_buffs")
local travel = require("lib/eunice_travel")
local services = require("lib/quick_move_services")

local function unavailable(speaker: Npc)
	speaker:sayOk("This service is currently unavailable.")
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
	if choice == 0 then
		npc:openShop(927003501)
	elseif choice == 1 then
		services.open(npc:speaker(9000032), user)
	elseif choice == 2 then
		lilin.open(npc:speaker(1201000), user)
	elseif choice == 3 then
		cygnus.open(npc:speaker(1101000), user)
	elseif choice == 4 then
		itemBuffs.open(npc, user)
	elseif choice == 5 then
		npc:openShop(927003502)
	elseif choice == 6 then
		services.open(npc:speaker(9201182), user)
	elseif choice == 7 then
		services.open(npc:speaker(2041016), user)
	elseif user.fieldId == 910000000 then
		npc:speaker(9030000):openStoreBank()
	else
		npc:sayOk("Fredrick's Store Bank is in the #bFree Market Entrance#k.")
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
