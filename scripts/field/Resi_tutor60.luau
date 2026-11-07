--!strict
-- Neglected Rocky Mountain (931000020): out of the lab with Vita, the arrow toward the road
local direction = require("lib/direction")
local resistance = require("lib/resistance")

if not resistance.inTutorial(user) then
	return
end
direction.begin(user, { lock = false })
resistance.talk(user:speaker(resistance.npc.vitaFree), {
	"It's been...a really long time since I've been outside the laboratory. Where are we?",
	{ me = "This is the road that leads to Edelstein, where I live! Let's get out of here before the Black Wings follow us." },
})
direction.finish(user)
user:showAvatarOriented("Effect/OnUserEff.img/guideEffect/aranTutorial/tutorialArrow1")
