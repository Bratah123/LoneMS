--!strict
-- Shallow Beach (3000100) cannon_tuto_06 (pt 9, on the spawn point): the user wakes and the monkey greets it
local cannoneer = require("lib/cannoneer")
local direction = require("lib/direction")

if not cannoneer.isTutorialBeginner(user) or user:questState(cannoneer.quest.restAndRecover) ~= cannoneer.kNotStarted then
	return
end
cannoneer.beginWalk(user)
user:forcedInput("down")
cannoneer.face(user, 0)
user:speaker(cannoneer.npc.monkey):sayOk("Ook! Ook!", { noEsc = true })
direction.finish(user)
