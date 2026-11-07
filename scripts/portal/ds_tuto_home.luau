--!strict
-- ds_tuto_home0 / ds_tuto_home1 in the burnt home (924020000): the commander's first thoughts, then a reminder
local demon = require("lib/demon")

local balloonPath = "Effect/OnUserEff.img/normalEffect/demonSlayer/"

if demon.step(user, "home") ~= "0" then
	return
end
if demon.step(user, "homeBalloon") ~= "1" then
	demon.setStep(user, "homeBalloon", "1")
	demon.startHelper(user, demon.quest.objectCheck0)
	user:showAvatarOriented(balloonPath .. "chatBalloon1")
	return
end
user:showAvatarOriented(balloonPath .. "chatBalloon0")
