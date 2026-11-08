--!strict
-- Node 0 of 940000180: Velderoth is gone, 25761 ends with Tear
local direction = require("lib/direction")
local kaiser = require("lib/kaiser")
local pantheon = require("lib/kaiser_pantheon")

user:forcedInput("none")
local shortGoodbye = user:quest(pantheon.quest.shortGoodbye)
if shortGoodbye.state == pantheon.kStarted then
	pantheon.finish(user:speaker(kaiser.npc.tear2), shortGoodbye, true)
end
direction.finish(user)
user:warp(pantheon.field.pantheon)
