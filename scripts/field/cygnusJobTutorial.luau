--!strict
-- Neinheart's Job Introduction (913040100-913040106), every entry: its Direction.img cygnusJobTutorial scene, the client moves on
local cygnus = require("lib/cygnus_advancement")

local scene = field.id - cygnus.field.jobDemo
user:setDirectionMode(true)
user:setInGameDirectionMode(true)
if scene < 0 or scene > cygnus.jobDemoLastScene or not user:showReservedEffect(`Effect/Direction.img/cygnusJobTutorial/Scene{scene}`) then
	user:setInGameDirectionMode(false)
	user:setDirectionMode(false)
	user:warp(cygnus.field.ereve)
end
