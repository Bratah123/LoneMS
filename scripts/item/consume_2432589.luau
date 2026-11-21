--!strict
-- Practice Ticket (2432589, notConsume): one practice floor, the ticket taken once inside
local theSeed = require("lib/the_seed")

local kFloorMin = 2
local kFloorMax = 40

if user.fieldId ~= theSeed.field.lobby then
	npc:sayOk("You can use a practice ticket only in the Tower of Oz lobby.")
	return
end
if user.seed:active() then
	npc:sayOk("Finish your climb before you practice.")
	return
end
local floor = npc:askNumber(
	`Which floor do you want to practice? Pick a floor from {kFloorMin} to {kFloorMax} that is neither a resting floor nor a guardian's floor. Your equipped Stupid Pills are used up.`,
	kFloorMin,
	kFloorMin,
	kFloorMax
)
local refusal = user.seed:startPractice(floor)
if refusal ~= nil then
	npc:sayOk(refusal)
end
