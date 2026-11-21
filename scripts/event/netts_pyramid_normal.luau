--!strict
-- Nett's Pyramid, Normal: the defense of 926010100
local nettsPyramid = require("lib/netts_pyramid")

-- The loader finds a party quest by the partyQuest key in this file
local event = nettsPyramid.event("normal")
event.partyQuest = nettsPyramid.partyQuest("normal")
return event
