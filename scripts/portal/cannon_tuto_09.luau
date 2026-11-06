--!strict
-- Rocket Start (912060200) cannon_tuto_09 (pt 9, on the jump pad): Cutter fires the cannon. Quest 2572 is not in v162.4
local cannoneer = require("lib/cannoneer")
local direction = require("lib/direction")

-- How long the flying visuals over the user repeat
local flyingMs = 7000
local launchDelayMs = 800

if not cannoneer.isStarted(user, cannoneer.quest.greatEscape) then
	return
end
local field = user.field
-- LP 599 would close Cutter's line: its UI lock runs CWvsContext::DestroyWindows
cannoneer.beginWalk(user)
user:speaker(cannoneer.npc.cutter):sayOk("All right! Let's go!", { noEsc = true })
field:removeNpc(field:findNpc(cannoneer.npc.cannonBallFired))
user:fieldSound("cannonshooter/fire")
user:showDirectionEffect(cannoneer.effect("flying/0"), flyingMs, 0, 0)
user:showDirectionEffect(cannoneer.effect("flying1/0"), flyingMs, 0, 0)
user:delay(launchDelayMs)
cannoneer.skipTo(user, cannoneer.field.rocketLaunch)
