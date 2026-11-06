--!strict
-- The Great Escape! (2568), start script, Cutter (1096005) in Survivor's Hut (3000200): the cannon launch
local cannoneer = require("lib/cannoneer")

if not npc:askAccept("You're back! Great. I got the Ignition Device all hooked up, so we can get back to civilization. Nothing left to do here, right? Let's roll!") then
	npc:sayOk("You're not done here? What could you POSSIBLY want to do on a mostly-deserted island?")
	return
end
if not quest:start() then
	npc:sayOk("Hold on, the cannon's not ready yet. Give me a minute.")
	return
end
cannoneer.launchCannon(user)
