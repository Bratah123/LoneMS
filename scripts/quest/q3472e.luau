--!strict
local papulatus = require("lib/papulatus")

local ETC_TAB = 4
local INVENTORY_FULL = "Your Etc inventory is full. Make some room, and I'll give you what you lost."
local piece = papulatus.item.piece

local missing: { number } = {}
for _, itemId in { piece, papulatus.item.medal } do
	if not user:hasItem(itemId) then
		table.insert(missing, itemId)
	end
end
if #missing == 0 then
	npc:sayOk(`You already have everything you need. Drop #t{piece}# into the crack of dimension.`)
	return
end
if user:freeSlots(ETC_TAB) < #missing then
	npc:sayOk(INVENTORY_FULL)
	return
end
for _, itemId in missing do
	if not user:canHold(itemId) then
		npc:sayOk(INVENTORY_FULL)
		return
	end
end
if not quest:complete() then
	return
end
for _, itemId in missing do
	user:gainItem(itemId)
end
