--!strict
-- Node 0 of the Key Keeper's Room (552000021): the Jett looks for the key, then the Key Keeper appears
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

user:forcedInput("none")
tutorial.balloon(user, tutorial.balloonImage.findTheKey)
user:progressMessage("Eliminate the Key Keeper and find the Master Key.")
tutorial.spawnKeyKeeper(user, field)
direction.finish(user)
