--!strict
-- Fluff, Cafe Master (1540104): sells a drink from the server's cafe menu for mesos
local rewards = require("lib/star_planet_rewards")

local menu = user:starPlanetCafeMenu()
if #menu == 0 then
	npc:sayOk("Welcome to Fluff's cafe! Sorry, we're still brewing today. Please come back later.")
	return
end
local choices = {}
for _, drink in menu do
	table.insert(choices, `#i{drink.itemId}# #t{drink.itemId}# ({drink.price} mesos)`)
end
local choice = npc:askMenu("Welcome to Fluff's cafe! What would you like to drink?", choices)
local drink = menu[choice + 1]
if drink == nil then
	return
end
local code = user:buyStarPlanetCafeDrink(drink.itemId)
if code == rewards.claim.done then
	npc:sayOk("Here you go! Enjoy your drink.")
elseif code == rewards.claim.notEnough then
	npc:sayOk("I'm sorry, you don't have enough mesos for that.")
else
	npc:sayOk(rewards.refusal(code))
end
