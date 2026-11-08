--!strict
-- A Proper Introduction (25000) start, Gaston (1402000): the plan for the Grand Pavilion
local phantom = require("lib/phantom")
local tutorial = require("lib/phantom_tutorial")

if quest.state ~= phantom.kNotStarted then
	return
end
tutorial.offerIntroduction(npc, user, quest)
