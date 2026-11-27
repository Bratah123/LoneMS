--!strict
-- [Battle Content] Alien Visitors (17206), start script: the light bulb's offer to visit the Spaceship Crash Site
local alienVisitors = require("lib/alien_visitors")

local kNotStarted = 0
-- game::field::kSharedInstance, the instance id of a field nobody owns
local kSharedInstance = 0

if quest.state ~= kNotStarted then
	return
end
if
	not npc:askYesNo(
		"A spaceship has crashed, and Visitors from another dimension are pouring out of it! I need adventurers of Lv. 200 and above. Will you come to the #bSpaceship Crash Site#k?"
	)
then
	npc:sayOk("Come and find me when you change your mind. The Dimensional Mirror in any town leads to the crash site.")
	return
end
if not quest:start() then
	return
end
local hub = alienVisitors.field.hub
if user.fieldId == hub then
	npc:sayOk("You are already here! Talk to me whenever your party is ready.")
	return
end
if user.instanceId ~= kSharedInstance then
	npc:sayOk("Finish what you are doing first, then take the Dimensional Mirror in any town to the Spaceship Crash Site.")
	return
end
require("lib/dimensional_mirror").enter(user, alienVisitors.mirrorHub, hub)
