--!strict
-- [Dimension Invasion] The Invasion (31835), start script: Piston's accept dialog
local kNotStarted = 0

if quest.state ~= kNotStarted then
	return
end
npc:sayNext("First Magnus, then the others... This is just too much!")
if not npc:askAccept("I don't know how these things got here and I don't know what they want, but we have to stop them. Will you help?") then
	npc:sayOk("You're actually refusing?! Guess I'll have to see if Edea can scrounge up another suicidal soldier...")
	return
end
if quest:start() then
	npc:sayOk("Gather your party and talk to me when you're ready to begin the #bDimension Invasion#k.")
end
