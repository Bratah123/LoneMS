--!strict
-- Ereve Grand Pavilion (915000500): Hilla's claim to the throne, then the Phantom leaves for Lumiere
local phantom = require("lib/phantom")
local tutorial = require("lib/phantom_tutorial")

if not phantom.isNewPhantom(user) then
	return
end
if phantom.isRecordDone(user, phantom.quest.introductionRecord) then
	user:warp(phantom.field.lumiere, phantom.portal.lumiereDeck)
end
if not phantom.isStarted(user, phantom.quest.properIntroduction) then
	return
end
phantom.enterSolo(user, field.id, phantom.event.tutorial)
phantom.setStage(user, field.id)
tutorial.grandPavilion(user, field)
user:warp(phantom.field.lumiere, phantom.portal.lumiereDeck)
