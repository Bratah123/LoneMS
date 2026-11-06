--!strict
-- Towards Maple Island (3000000), the ship of The New Adventure Begins (2573): the crew, then the walk to node 0
local cannoneer = require("lib/cannoneer")

local skipperX, skipperY = 2209, -107
local reitingX, reitingY = 2046, -62

if not cannoneer.isTutorialBeginner(user) then
	return
end
if user:questState(cannoneer.quest.restAndRecover) ~= cannoneer.kNotStarted then
	user:warp(cannoneer.field.shallowBeach)
end
cannoneer.enterSolo(user, field.id, cannoneer.event.ship)
local voyage = user:quest(cannoneer.quest.newAdventure)
if voyage.state == cannoneer.kNotStarted then
	voyage:forceStart()
end
if voyage.state == cannoneer.kStarted then
	voyage:forceComplete()
end
cannoneer.beginWalk(user)
user:forcedInput("none")
if field:findNpc(cannoneer.npc.skipper) == 0 then
	field:spawnNpc(cannoneer.npc.skipper, skipperX, skipperY)
end
if field:findNpc(cannoneer.npc.reiting) == 0 then
	field:spawnNpc(cannoneer.npc.reiting, reitingX, reitingY)
end
user:forcedInput("right")
