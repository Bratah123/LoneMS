--!strict
-- Lumiere (150000000): a Phantom back from the Grand Pavilion becomes a 1st job Phantom (2400)
local phantom = require("lib/phantom")
local tutorial = require("lib/phantom_tutorial")

if not phantom.isNewPhantom(user) or not phantom.isRecordDone(user, phantom.quest.introductionRecord) then
	return
end
tutorial.firstJob(user)
