--!strict
-- Maple Island item boxes, the item goes to the user until fields drop items
local island = require("lib/maple_island")

local jumpQuestItem = 4033915
local boardingTicket = 4033914

if user.fieldId == island.field.dangerousForest then
	if user:questState(island.quest.jump) == island.kStarted and not user:hasItem(jumpQuestItem) then
		user:gainItem(jumpQuestItem)
	end
elseif user.fieldId == island.field.southperry then
	if user:questState(island.quest.flustered) == island.kStarted and not user:hasItem(boardingTicket) then
		user:gainItem(boardingTicket)
	end
else
	log(`{user.name} opened reactor {reactor.id} in field {user.fieldId}, which drops nothing here`)
end
