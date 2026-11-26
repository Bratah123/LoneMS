--!strict
-- Map.wz onUserEnter of the Crimson Sky stages (240080100-240080500): the stage's objective
local dragonRider = require("lib/dragon_rider")

local text = dragonRider.stageNotice[field.id]
if text ~= nil and user.partyQuest ~= nil then
	user:message(text)
end
