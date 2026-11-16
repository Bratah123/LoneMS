--!strict
-- east00_866103000 (866103000), portal east00: the tutorial's way on
local scene = require("lib/beast_tamer_tutorial_scene")
local tutorial = require("lib/beast_tamer_tutorial")

local function hint(): string
	if user:questState(tutorial.quest.saveCat1) == 0 then
		return "Talk to the trapped Arby first."
	end
	if user:questEx(tutorial.quest.saveCat1, "react1") == tutorial.key.done then
		return "Arby is free. Talk to Arby first!"
	end
	return "Press Ctrl to break the trap around Arby."
end

scene.leave(user, user.fieldId, hint())
