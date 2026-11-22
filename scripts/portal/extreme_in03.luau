--!strict
-- Monster Park lobby (951000000), portal in03: the Extreme gate and Spiegelette's field list
local monsterPark = require("lib/monster_park")
local partyQuest = require("lib/party_quest")

local tier = monsterPark.gateTier(user, monsterPark.extremeTier)
if tier == nil then
	return
end

local speaker = user:speaker(monsterPark.npc.spiegelette)
local extremes = user:monsterParkExtremes()
if #extremes == 0 then
	speaker:sayOk(monsterPark.text.unavailable)
	return
end
local choices: { string } = {}
for _, extreme in extremes do
	table.insert(choices, extreme.name)
end
local text = `Which of my fields will you take on? Every member needs a #b#t{tier.ticket}##k. You have #b{user:itemCount(tier.ticket)}#k.#b`
local extreme = extremes[speaker:askMenu(text, choices) + 1]
if extreme == nil then
	return
end
partyQuest.start(speaker, user, extreme.event)
