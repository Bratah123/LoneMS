--!strict
-- Sprite (2133004): leads the party out of 930000400 after the marbles, and checks or re-issues the Purple Stone of Magic in 930000500
local poisonHaze = require("lib/poison_haze")

local field = poisonHaze.field
local item = poisonHaze.item

local run = user.partyQuest
if run == nil then
	npc:sayOk("The forest remembers those who protect it.")
	return
end

local fieldId = user.fieldId
if fieldId == field.capture then
	npc:sayOk("You have purified the Sprights. Let me guide you to the next clearing!")
	local after = user.partyQuest
	if after ~= nil then
		after:signal("next")
	end
elseif fieldId == field.jump then
	if user:hasItem(item.purpleStone) then
		npc:sayOk("You found the Purple Stone of Magic! Follow me to the altar.")
		local after = user.partyQuest
		if after ~= nil then
			after:signal("stone")
		end
		return
	end
	if run.state.stoneDropped == true then
		run:signal("stone")
		return
	end
	npc:sayOk("Search the boxes up high.")
else
	npc:sayOk("The forest remembers those who protect it.")
end
