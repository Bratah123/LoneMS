--!strict
-- Node 0 of Wrecked Airship 2 (552000040): the Jett's thoughts, the pendant, then Scene Change 3
local tutorial = require("lib/jett_tutorial")

-- Map.wz Effect.img newPirate pendant_w for a female Jett, pendant_m for a male one
local femaleGender = 1

user:forcedInput("none")
tutorial.balloons(user, "balloonMsg2", tutorial.balloonMsg2Delays)
tutorial.screen(user, if user.gender == femaleGender then "pendant_w" else "pendant_m")
user:delay(tutorial.screenMs.pendant)
tutorial.moveOn(user, tutorial.field.sceneChange3)
