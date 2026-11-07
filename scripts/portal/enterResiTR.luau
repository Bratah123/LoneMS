--!strict
-- Training Room Entrance (310010010), portal in00: the elevator to the training rooms A-D
local demon = require("lib/demon")
local demonJob = require("lib/demon_advancement")

demonJob.elevator(user:speaker(demon.npc.elevatorControl), user)
