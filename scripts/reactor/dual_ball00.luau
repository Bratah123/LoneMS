--!strict
-- Glass marble (1032001), Marble Room (910350000): the Opalescent Glass Marble of 2623 drops where it stood
local dualBlade = require("lib/dual_blade")

local marble = dualBlade.item.opalescentGlassMarble
if dualBlade.isStarted(user, dualBlade.quest.bladeRecruit)
	and not user:hasItem(dualBlade.item.mirrorOfInsight)
	and not user:hasItem(marble)
then
	reactor:dropItem(marble)
end
