--!strict
-- Suspicious Laboratory (931000010): the player's thought balloon until Vita speaks
local resistance = require("lib/resistance")

if resistance.inTutorial(user) and resistance.tutorialKey(user, resistance.vitaKey) == "" then
	user:showAvatarOriented("Effect/OnUserEff.img/guideEffect/resistanceTutorial/userTalk")
end
