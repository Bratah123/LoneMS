--!strict
-- Nett's Pyramid, Hard: the defense of 926010300, whose mobs carry their own scaling types
local nettsPyramid = require("lib/netts_pyramid")

-- The loader finds a party quest by the partyQuest key in this file
local event = nettsPyramid.event("hard")
event.partyQuest = nettsPyramid.partyQuest("hard")
return event
