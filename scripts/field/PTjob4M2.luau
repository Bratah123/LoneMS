--!strict
-- Leafre Treasure Vault (915010201): the Phantom turns to Aria's portrait
local direction = require("lib/direction")
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isStarted(user, phantom.quest.empressAndThief) or not phantom.firstTime(user, "leafreVault") then
	return
end
direction.begin(user, { lock = false })
user:forcedInput("right")
user:delay(600)
user:forcedInput("none")
direction.talk(user, {
	me("(That portrait on the wall... I'd know that face anywhere.)"),
	me("(Aria. Of all the things I ever stole, you were the one I never could.)"),
})
direction.finish(user)
