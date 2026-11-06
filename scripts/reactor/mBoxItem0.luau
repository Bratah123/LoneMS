--!strict
-- Maple Island item boxes and the Coco Island Oak Barrels (1209001), the quest item drops where the box stood
local cannoneer = require("lib/cannoneer")
local island = require("lib/maple_island")

local jumpQuestItem = 4033915
local boardingTicket = 4033914

if user.fieldId == island.field.dangerousForest then
	if user:questState(island.quest.jump) == island.kStarted and not user:hasItem(jumpQuestItem) then
		reactor:dropItem(jumpQuestItem)
	end
elseif user.fieldId == island.field.southperry then
	if user:questState(island.quest.flustered) == island.kStarted and not user:hasItem(boardingTicket) then
		reactor:dropItem(boardingTicket)
	end
elseif user.fieldId == cannoneer.field.cocoIslandSea then
	if cannoneer.isStarted(user, cannoneer.quest.stranded2) and not user:hasItem(cannoneer.item.kindling) then
		reactor:dropItem(cannoneer.item.kindling)
	end
else
	log(`{user.name} opened reactor {reactor.id} in field {user.fieldId}, which drops nothing here`)
end
