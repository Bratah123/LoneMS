--!strict
-- Alcaster (2020005), El Nath, Npc.wz script oldBook1: the Kanna's 57429 and 57433, then his rare items after 3035
local kannaStory = require("lib/kanna_story")

-- Alcaster's Book of Ancient, the last quest of his line
local bookOfAncientQuest = 3035
local completed = 2
local maxCount = 100

local rareItems = {
	{ item = 2050003, price = 300 },
	{ item = 2050004, price = 400 },
	{ item = 4006000, price = 5000 },
	{ item = 4006001, price = 5000 },
}

if kannaStory.serve(npc, user) then
	return
end
if user:questState(bookOfAncientQuest) ~= completed then
	npc:sayOk("I worry about #bThe Book of Ancient#k...")
	return
end
local choices: { string } = {}
for _, entry in rareItems do
	table.insert(choices, `#z{entry.item}# - {entry.price} mesos`)
end
local index = npc:askMenu("Thanks to you, #bThe Book of Ancient#k is safely sealed. As a sign of appreciation for your hard work, I'll sell some items in my possession to you and ONLY you. Pick out the one you want!", choices)
local entry = rareItems[index + 1]
if entry == nil then
	return
end
local count = npc:askNumber(`#b#z{entry.item}##k?\r\nSince you helped me, I'll sell it to you for cheap. It'll cost you #b{entry.price} mesos#k each. How many would you like?`, 1, 1, maxCount)
if count < 1 or count > maxCount then
	return
end
local cost = count * entry.price
if user.money < cost then
	npc:sayOk("It seems you don't have enough mesos.")
	return
end
if not user:exchange({ [entry.item] = count }, -cost) then
	npc:sayOk("Please make some more space in your inventory.")
	return
end
npc:sayOk("Thanks for your purchase.")
