--!strict
-- east00_866107000 (866107000), portal east00: the tutorial's way on
local beastTamer = require("lib/beast_tamer")
local scene = require("lib/beast_tamer_tutorial_scene")
local tutorial = require("lib/beast_tamer_tutorial")

local quest = tutorial.quest

local function hint(): string
	if user:questState(quest.wolfFight) ~= beastTamer.kCompleted then
		return "Take care of the wolves and talk to Arby first."
	end
	if user:questState(quest.becomingHero) == beastTamer.kStarted then
		return "Press S to spend your Ability Points, then tell Arby."
	end
	return "Arby still has something to tell you."
end

scene.leave(user, user.fieldId, hint())
