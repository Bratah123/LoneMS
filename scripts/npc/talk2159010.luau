--!strict
-- J (2159010) behind the Mine (931000030): the Resistance's promise ends the tutorial, then Edelstein
local resistance = require("lib/resistance")

if not resistance.inTutorial(user) then
	npc:sayOk("Remember, kiddo: not a word about the Resistance. Now head on home to Edelstein.")
	user:warp(resistance.field.edelstein, resistance.edelsteinArrival)
end
local vita = resistance.npc.vitaFree
resistance.talk(npc, {
	"Looks like we lost him. Of course, I could've easily handled him, no problemo, but I wasn't sure I could protect you kiddos at the same time. *chuckle* What're you two doing here anyway? Didn't your parents warn you to steer clear of the mines?",
	{ npc = vita, text = "It's my fault! #h # was just trying to help! #h # rescued me!", flip = true },
	"Rescued you, eh? Hm, you are dressed kind of funny, little girl. Ooooh. Were you a prisoner of the Black Wings?",
	{ npc = vita, text = "#b(Vita quickly explains the situation.)#k", flip = true },
	"Ah, yes, I knew the Black Wings were up to something dangerous. I knew it all along. I must tell the others so we can devise a plan.",
	{ me = "But who are you? Where did you come from? And why did you rescue us?" },
	"I suppose I can't hide it after everything you've seen today, including but not limited to my heroic rescue and brazen bravery. *cough* You know our grand city of Edelstein is currently under the control of the Black Wings, right?",
	"The stolen mines, the occupation of City Hall, the existence of the Watchmen... They are all signs that we no longer have our liberty. Despite all that, the Black Wings will never rule our hearts!",
	"I am a proud member of the Resistance, a group secretly fighting and undermining the Black Wings. I cannot tell you who I am, but I go by the codename of J.",
	"Now, please return to town and stay away from the mines. As for you, Vita, come with me. If you're left unprotected, I fear the Black Wings will come look for you. No one can keep you safe like I can! Now, keep my words a secret. The fate of the Resistance depends on your discretion.",
	{ me = "Wait, before you go, tell me one thing. How can I join the Resistance?" },
	"Ah, little youngling, so you wish to fight the Black Wings, do you? Your heart is noble, but there is little you can do to aid our efforts until you reach Lv. 10. Do so, and I will have someone from the Resistance contact you. That's a promise, kiddo. Now, I must be off, but perhaps we will meet again someday!",
})
user:quest(resistance.quest.tutorial):forceComplete()
user:gainExp(90, true)
user:warp(resistance.field.edelstein, resistance.edelsteinArrival)
