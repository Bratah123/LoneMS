--!strict
-- The Shade in Fox Point: 38004-38030, 38060-38063, scenes and NPC talks
local shade = require("lib/shade")
local direction = require("lib/direction")
local tutorial = require("lib/shade_tutorial")

local story = {}

local ids = shade.quest
local fields = shade.field
local npcs = shade.npc

-- user.instanceId outside any instance
local kSharedInstance = 0

-- Eunwol Fox Ears and Eunwol Foxtail, the 38018 gift the Shade tries on
local foxEars = 1004039
local foxTail = 1102650

local effect = {
	foxGodStone = "Effect/Direction15.img/effect/tuto/foxgod/stone",
	foxGodBlessing = "Effect/Direction15.img/effect/tuto/foxgod/eunwol",
	passOnMoonbeam = "Effect/Direction15.img/effect/tuto/passon/rang",
	passOnShade = "Effect/Direction15.img/effect/tuto/passon/eunwol",
	balloon = "Effect/Direction12.img/effect/tuto/BalloonMsg0/2",
}

-- Scene pauses in ms, each as long as the effect or walk it waits on
local pause = {
	arrive = 2000,
	short = 500,
	stone = 2100,
	blessing = 2500,
	passOnMoonbeam = 1000,
	passOnShade = 2300,
	look = 1000,
	tattoo = 2400,
	balloon = 2000,
	afterScene = 1000,
}

-- The balloon over the Tiger, above its head
local kTigerBalloonY = -135

-- 410000000 out00 is the Fox Tree path; sp 2 stands by Silver's house
local kFoxTreePath = "out00"
local kVillageEast = 2
-- 100000000 gm00, where the Interdimensional Portal lands
local kHenesysGate = "gm00"

-- 940200040 Old Tiger spots and the 940200050 Tiger Chief spot, on the floors
local oldTigerSpots = {
	{ x = -230, y = 25 },
	{ x = 80, y = 25 },
	{ x = 490, y = 25 },
	{ x = 800, y = 25 },
	{ x = -200, y = -215 },
	{ x = 200, y = -215 },
	{ x = 600, y = -215 },
	{ x = -200, y = -455 },
	{ x = 200, y = -455 },
	{ x = 600, y = -455 },
}
local tigerChiefSpot = { x = -300, y = 85 }
local kChiefTimer = "chief"
local kChiefTimerSeconds = 1

local kRoomText = "Make some room in your inventory and talk to me again."
local kRoomRetryText = "Make some room in your inventory, then try again."

type Dialog = { noEsc: boolean?, playerSpeaks: boolean? }

local function questState(user: User, questId: number): number
	return user:questState(questId)
end

local function inProgress(user: User, questId: number): boolean
	return questState(user, questId) == shade.kStarted
end

local function isDone(user: User, questId: number): boolean
	return questState(user, questId) == shade.kCompleted
end

local function notStarted(user: User, questId: number): boolean
	return questState(user, questId) == shade.kNotStarted
end

-- A started step whose record its scene has not written yet
local function pending(user: User, questId: number): boolean
	return inProgress(user, questId) and user:quest(questId).record ~= shade.clear
end

local function markClear(user: User, questId: number)
	user:quest(questId):setRecord(shade.clear)
end

local function spawnOnce(field: Field, templateId: number, x: number, y: number): number
	local objectId = field:findNpc(templateId)
	if objectId == 0 then
		objectId = field:spawnNpc(templateId, x, y)
	end
	return objectId
end

local function removeNpcs(field: Field, objectIds: { number })
	for _, objectId in objectIds do
		field:removeNpc(objectId)
	end
end

local function think(npc: Npc, text: string)
	npc:sayNext(text, { playerSpeaks = true })
end

local function thinkLast(npc: Npc, text: string)
	npc:sayOk(text, { playerSpeaks = true })
end

local function enterSolo(user: User, event: string, fieldId: number)
	if user.instanceId == kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

export type Page = string | { text: string, speaker: number?, player: boolean? }

export type Side = {
	pages: { Page },
	yes: { Page }?,
	no: Page?,
}

export type Talk = {
	start: Side?,
	finish: Side?,
	-- What the NPC says while the quest it gave or ends is still under way
	waiting: string?,
}

-- Quest.wz Say.img of the steps the NPCs give and end, page for page
local talk: { [number]: Talk } = {
	[38000] = {
		finish = {
			pages = {
				"Oh, hey human. You're finally here! I figured you wandered off by now.",
			},
		},
	},
	[38001] = {
		start = {
			pages = {
				"Actually, I got in a lot of trouble with the grown-ups. They said I can't trust strangers, and that you might be dangerous. But look at you! No claws, no fangs. You're like a tasty bunny. ",
				"The grown-ups still said no. They don't care how soft or flabby or delicious you are. If you're going to get anything done here, I guess you'll need to talk to my grandpa. He's the oldest guy in town!   ",
			},
			yes = {
				"Oh, and my grandpa hates rude folks! So be extra polite when you meet him. Or else. ",
			},
			no = "Don't worry, human. My grandpa's so old, he can't even chew meat that well. You're probably safe. Probably. ",
		},
		finish = {
			pages = {
				"So, you're this new-fangled 'human' causing the stir around here. My goodness, just look at you! No ears, no tail... What a pity. You probably can't even feed yourself, poor thing. ",
				{ text = "Look, this is all a big misunderstanding. Where I'm from-", player = true },
				"I'm sure you're very special where you're from, child. But here, we really must take care of you before you become someone's snack. Ah, I know what we'll do. You can stay in the abandoned home for now. I doubt the neighbors will eat you there. ",
				{ text = "No, I must return to-", player = true },
				"No, no, it's no trouble at all. Us foxes are a very warmhearted kind. Even sickly-looking prey like you, we treat with dignity and respect. Now, see that house over there? That's where you'll stay. Make yourself at home. ",
			},
		},
	},
	[38003] = {
		start = {
			pages = {
				"I trust you liked the house. Good, good. Now is the time for you to meet your neighbors. Better get your rice cakes. Ahh, but you probably don't know about those. It's our tradition to give rice cakes to our new neighbors when we move somewhere new. It's a good way to make friends, and take their minds off of eating you.",
				"I've got some rice cakes around here somewhere... Ahh, here they are. A little old, but they're so chewy no one will notice. Now, hurry along. Everyone knows about you, so they're probably wondering why you haven't brought their cakes yet. Get going, then. Go on!  ",
			},
			yes = {
				"Here are your cakes. Run along now, and make a good impression. ",
			},
			no = "Don't worry, I told everyone you're not to be eaten. They'll be quite friendly! ",
		},
		finish = {
			pages = {
				"How did everything go? Goodness, you look worn out. ",
			},
			yes = {
				"Ahh, you got some housewarming gifts! See, foxes can be quite kind to those they do not intend to eat. ",
			},
		},
		waiting = "Go on. These cakes aren't getting any fresher. Quite the opposite, in fact.",
	},
	[38004] = {
		start = {
			pages = {
				"All you need to do now is pay a visit to the Fox God. He is the guardian of all Pointy-Ear Foxes. We are born under his watchful gaze and receive his blessing. It's only proper that you get it too.",
				"Can't send you alone, though. You'll probably get lost. Ah! Moonbeam can go with you. Moonbeam, take our friend to see the Fox God. That will keep you out of mischief for at least a few minutes...",
				{ text = "Oh Grandpa, I'm not a kit anymore! I can take care of myself. Hmph. Well, I'll get there first, so No-Ears here can just follow me. Hey, maybe I should have named you that!", speaker = 3002000 },
			},
			yes = {
				"Tsk tsk, such attitude. Go on. Moonbeam will be at the Fox Tree by the time your sad human legs get you there. ",
			},
			no = "You don't have to be so nervous. It's quite simple. ",
		},
		waiting = "Moonbeam is already at #rFox Tree#k. You should hurry. ",
	},
	[38005] = {
		start = {
			pages = {
				"Now that you have a spirit, you must be able to hunt for yourself. Hunting should be easy as long as you do exactly what I told you! ",
				"Don't worry, it's easy. We all learn to hunt by ourselves. Failure just means starvation!",
				"Just kidding. Kinda. I know you're still really weak, so I'll feed you even if you fail. But keep in mind that real foxes must know how to hunt. Let's get started!",
			},
			yes = {
				"It's your first hunt, so I'll go easy on you. #o2400200#s will be easy enough prey for you. They're what the smallest kits learn to hunt first. Get me #r10 #t4009219#s#k. And don't think you can get out of this! I'll be watching.",
			},
			no = "A fox has to know how to get their own food. No freeloading! Get hunting!",
		},
		finish = {
			pages = {
				"How goes the hunt? I hope you didn't come back empty-handed! ",
			},
		},
		waiting = "You can't call yourself a Pointy-Ear Fox if you can't even hunt stupid caterpillars!",
	},
	[38006] = {
		start = {
			pages = {
				"Hey, not bad! I was worried you were too spongy to be any good at hunting. But you're a natural! I'll tell you a secret... Lumps almost starved because it took him a week to catch his first prey. A week! I, of course, succeeded on my first try.",
				"All right, tasting time! You just break off the legs like so, the antennae like so, and voila! Here, eat this. Mmmm, crunchy AND savory.",
				"Why aren't you eating? You picky about your grub? Oh, or was it the crack about kits eating these? Well, whatever. You need to step up your hunting anyway, so let's get you some fine cuisine.",
			},
			yes = {
				"Let's try #o2400201#s this time. They're kind of annoying because they fly around, but the meat is fantastic. My favorite meal! You're pretty big, so maybe like #r15 #t4009220##k will do. ",
			},
			no = "No? Then eat it! I'm just gonna stuff it in your face!",
		},
		finish = {
			pages = {
				"How goes the hunt? I hope you didn't come back empty-handed! ",
			},
		},
		waiting = "You can't call yourself a Pointy-Ear Fox if you can't even hunt stupid caterpillars!",
	},
	[38007] = {
		start = {
			pages = {
				"Y'know, you look kind of dumb but your hunting skills are still better than Lumps! #o2400201# is much, much tastier than #o2400200#, but it always gets stuck in my teeth. Here, have some.",
				"Are you for real? You're so picky! THAT'S why you don't have ears or a tail. You gotta try new things! How about some #t4009221#s? Can you eat those?",
			},
			yes = {
				"The thing is, they're hard to get. Momma #o2400202# is really protective because we took so many. Now she carries them on her head! Crazy, right? I think #r20 #t4009221#s#k will be enough for you.  ",
			},
			no = "You're impossible to please, you know that? If you're not gonna eat bugs, you have to eat SOMETHING! ",
		},
		finish = {
			pages = {
				"How goes the hunt? I hope you didn't come back empty-handed! ",
			},
		},
		waiting = "You can't call yourself a Pointy-Ear Fox if you can't even hunt stupid caterpillars!",
	},
	[38008] = {
		start = {
			pages = {
				"I'm glad you're not too dumb. I mean, I was thinking of leaving you again at the Fox Tree, but you're not half bad. ",
				"Anyway, you should head back to town. I heard everyone prepared something for you. Adults usually have a gift for baby foxes when they succeed at their first hunt. You should go see it for yourself. It was really hard to get. ",
			},
			yes = {
				"Er... I was only helping the adults because they were busy! I had no choice! Don't get me wrong, I never, ever stepped up to help first.",
			},
			no = "Do you know how much time and energy I spent on that gift? Go to your house! Now!",
		},
		waiting = "Did you forget where your house is? It's not as tasty if it cools... No, no. Just go already!",
	},
	[38009] = {
		finish = {
			pages = {
				"Aha, you went around town to thank everyone? Good on you. ",
			},
		},
		waiting = "You got the gift from the townsfolk, right? Oh, you're on your way to thank them? What a sweetheart you are! ",
	},
	[38010] = {
		start = {
			pages = {
				"Ahh, you're wondering about how cold everyone is. Why, that's simple. You didn't get them a gift in return. ",
				"It's tradition for us to give a little something when we get something. If you get a steak, it's only natural to give a slice or two back.",
				"Relax, no one's going to eat you over this. You're an outsider. They understand. It's still not too late to make up for it, either.",
			},
			yes = {
				"You already ate your gift, of course, and you're too weak to get anything big, but some #r#t4009222##k items will do. Let's say, oh, 20? ",
			},
			no = "We are very kind and generous, but don't let misunderstandings like this go on. You should at least prepare a little something in return.",
		},
		finish = {
			pages = {
				"Did you get the gifts yet? Let's not take too long with this.",
			},
			yes = {
				"You're really not the smoothest talker, so let me take care of this. I'll give out these #t4009222#s for you. Don't worry about a thing. ",
			},
		},
		waiting = "Where are those #r#t4009222##ks? You should hurry. Better late than never, but everyone has their limits. ",
	},
	[38012] = {
		start = {
			pages = {
				"I hear that Moonbeam gave you something special. I had a feeling she wanted to look after you. She gets very attached to certain people, probably because she lost her parents so young. Please do take care of her as well.",
				"I think it is time for you to take the test. Well, I call it a test, but it's more like a coming-of-age ceremony. Passing this test will give you the right to take part in town meetings, lucky you! You'll be acknowledged as a true fox, too. What do you think? Do you want to take the test?",
			},
			yes = {
				"Very well. Every member of the town will have a different part of the test for you to take. Get five paw stamps and then return to me. Start with #r#p3002007##k. ",
			},
			no = "My apologies. I didn't mean to burden you so quickly. You know, #p3002001# hasn't passed the test yet either...  ",
		},
		finish = {
			pages = {
				"Did you get all the paw stamps?",
			},
			yes = {
				"Splendid! You passed all the tests. From now on, I, #p3002005#, Chief of Fox Point Village, hereby declare you a true fox, one of our kin. Accept my paw stamp as proof!  \r\n                                                       #fUI/DialogImage.img/quest/0",
			},
		},
		waiting = "Get me five paw stamps, and you will at last be an honorary fox. ",
	},
	[38013] = {
		start = {
			pages = {
				"Wow, you're taking the fox test already? I'm not sure how you'll do without ears or a tail. But hey, worth a try, right? ",
				"I want to see you take down #r#o2400204#s#k and #r#o2400205#s#k. Can you do #r25#k each in #b10 minutes#k? Any Pointy-Ear Fox can handle it.",
			},
			yes = {
				"All right, #r25#k #r#o2400204#s#k and #r25#k #r#o2400205#s#k it is! You've got #b10 minutes#k, so don't dally. And don't think I'll go easy on you, either. I'm the only fox that has to hunt trees instead of food. I don't have sympathy for anyone.",
			},
			no = "Is 25 too many? Ha, too bad! ",
		},
		finish = {
			pages = {
				"Done already? Wow, you brushed up on your hunting skills in a hurry. All those bugs you ate must've done you some good! ",
			},
			yes = {
				"Here you go, pal. The woodcutter fox says you're all right. But now you gotta impress #r#p3002006##k the teacher. He's a stiff one, so good luck. \r\n                                                                 #fUI/DialogImage.img/quest/0",
			},
		},
		waiting = "You've only got #r10 minutes#k, you know. #r25 #o2400204#s#k and #r25 #o2400205#s#k in that time might be a stretch for you!",
	},
	[38015] = {
		start = {
			pages = {
				"Finally, you're here! I hope you're as good as Teacher says. The chicks living around here are vicious little things, picking on our poor kits. We need someone to teach them a lesson, and it looks like that someone is you. Can you do it? ",
				"Our babies are going to learn to fear chicks unless we do something. You won't stand for that, will you? It's unnatural! ",
			},
			yes = {
				"Great, just kick around #r60 #o2400206#s#k for us. That should teach them to clean up their act. Now hurry! Time's wasting!  ",
			},
			no = "If the adults get involved, the mother chickens will come over and pick a fight with us. Better for a scrawny human to take care of it for us. ",
		},
		finish = {
			pages = {
				"Did you rough up all the #o2400206#s?",
			},
			yes = {
				"Finally. I can breathe a little easier without those stupid chicks poking around our kits. Here, take my paw stamp. You earned it. #rMrs. #p3002008##k will have your next test.  \r\n                                                                 #fUI/DialogImage.img/quest/0",
			},
		},
		waiting = "Defeat #r60 #o2400206#s#k and I'll give you my paw stamp of approval. ",
	},
	[38016] = {
		start = {
			pages = {
				"Ohh, hello! Your skin looks so pale and sensitive today. You know, we were talking like we do, and we thought it would be lovely to see those #o2400206#s get taught a lesson, don'tcha know! You see, they got rather cross and called in their kin, and started picking on #p3002001# and #p3002004# again! Those poor dears! Can't you do something about it? ",
			},
			yes = {
				"The #r#o2400207##k crew is even worse than those other chicks. They're a menace! If you can teach some manners to #r60#k of them, I think that'll be enough to keep them quiet for a while. I'll even give you my stamp of approval, don'tcha know! ",
			},
			no = "You should see #p3002001# and #p3002004# for yourself. Those poor little dears! I'm sure even your frail heart would be moved by their pain. Help them, and you'll earn my paw stamp. ",
		},
		finish = {
			pages = {
				"That'll show those punks! Great work. Here is my paw stamp, don'tcha know. ",
			},
			yes = {
				"Let's see how many stamps you have so far. One, two, three, four. You just need one more. I think it's time for you to meet #r#p3002000##k. I've heard so much about you two, don'tcha know!\r\n                                                                 #fUI/DialogImage.img/quest/0",
			},
		},
		waiting = "Defeat #r60 #o2400207#s#k and I'll give you my paw stamp. Like this, bam! ",
	},
	[38017] = {
		start = {
			pages = {
				"Whoa, you got four paw stamps already? Maybe you're not so helpless after all. Here, I can just give you mine. Oh, the whole test thing isn't required or anything. It's my paw stamp, so I can do whatever I want! Where do you want it? Here? Or there?",
			},
			yes = {
				"Wait, I think Grandpa's looking this way. He keeps treating me like a kit, even though I passed my own test! Anyway it's up to me, but I know that he'll nag on me if he found out. So gimme a second. ",
			},
			no = "No? Why not? It's up to each fox to decide what their stamp is worth. I got my paw stamp from Mrs. #p3002008# after babysitting her kids for, like, an hour. ",
		},
		finish = {
			pages = {
				"Now, now! Hurry! ",
			},
			yes = {
				"Here it is. Now you have five paw stamps. Go to Grandpa, and remember, this is a secret between you and me! \r\n                                                                 #fUI/DialogImage.img/quest/0",
			},
		},
	},
	[38018] = {
		start = {
			pages = {
				"It feels like only yesterday you came to this town, and... Wait, was it yesterday? I don't remember. Anyway, now you're an official fox! I'm very proud of you. You should be proud of you too. ",
				"Oh, and I hear our people prepared another gift to mark your achievement. They put a lot of time and effort into it, and it is quite astounding! ",
				"I know that you will love it too. It's at your house, so hurry on home. ",
			},
			yes = {
				{ text = "A gift from the foxes... That can't be good. The harder they worked, the worse I'm going to feel about this... ", player = true },
			},
			no = "Are you worried about the return gifting thing? Don't worry, the gift for becoming a full fox doesn't count. We're creatures of reason, after all.  ",
		},
		waiting = "The gift is in your house. You'll love it! ",
	},
	[38019] = {
		finish = {
			pages = {
				"Oh, Shade, thank goodness! What do we do? It's raining!",
			},
		},
	},
	[38020] = {
		start = {
			pages = {
				"It simply never rains in our village. If it does, that means #ra fox is crying somewhere#k. It takes more than a few tears to bring a downpour like this. What worries me is that #r#p3002000##k is missing.",
				"No one in town is crying, so it must be Moonbeam. She hasn't cried a tear since she lost her mother and father, though. Something awful must have happened. Can you find her?  ",
			},
			yes = {
				"It's all so terrible. Losing Moonbeam's parents was such a tragedy, and I couldn't bear to lose her, too. Let's focus on finding her for now. She was last seen under the #rFox Tree#k.  ",
			},
			no = "This is way too much rain for one little fox to make. We need to find her now! ",
		},
		waiting = "I don't know how I'm going to live if something happens to Moonbeam.",
	},
	[38023] = {
		start = {
			pages = {
				"Those rowdy tigers from over the hills come to our village once in a while to steal a bride. It's always a pain dealing with the beasts we don't usually eat. If it weren't for you, things might not have turned out so well. Thank you so much. I scolded Moonbeam, which should keep her out of trouble for all of five minutes. ",
				"We did acknowledge you as a fox, but to tell you the truth, we still thought of you as an outsider. I know that must be a shock to you, but this time I promise it's different. You really...feel like my own kit. Part of my family. ",
				"#eThat is why...\r#n\nWe prepared you a very special gift! I also helped this time. This is something totally different from your previous gifts, so I'm SURE you'll just love it.",
				" You'll be amazed, I'm sure. The gift is at your house, so go on.",
			},
			yes = {
				{ text = "I should really prepare myself for this one. I can't bear to imagine how shocking it will be...  ", player = true },
			},
			no = "No? You're blushing, you know. You really don't need to say no. We want to thank you.",
		},
		waiting = "It is on a whole new level of gifts. Mm-hmm, that's right.",
	},
	[38024] = {
		finish = {
			pages = {
				"Hm? What's happening in town? #p3002010# is back. ",
			},
		},
		waiting = "Everyone is making such a fuss. ",
	},
	[38025] = {
		start = {
			pages = {
				"Moonbeam was crying? Ahh, I was afraid of this. She was especially close to you. Well, #r#p3002010##k is back in town. He's the owner of the house you're staying at, remember. ",
				"I suppose we can't keep it a secret from you forever. But Moonbeam is still a child and has a soft heart. I'm sure she couldn't bear to tell you. It'll be best to hear the details from #r#p3002010##k yourself. ",
			},
			yes = {
				"Ah, don't worry about the house. He's just here to say hello and pick up a few things. I'm sure he'll be going again soon. What you do after you speak to #r#p3002010##k is up to you. ",
			},
			no = "I am Moonbeam's grandpa, after all. I don't want to tell you things she doesn't want tell you herself. ",
		},
		finish = {
			pages = {
				"You must be Shade! Earless and tailess, just like everyone said. That makes you #ehuman#n, right? Did you come from #e#rMaple World#k#n?",
				{ text = "Yes, but how do you know about Maple World? Have you been there? What's it like now?", player = true },
				"Whoa, slow down. I've never been to Maple World. You can only get there by crossing dimensions. I've met travelers from there... There's a whole bunch of humans in Pantheon, for example. You know about the Interdimensional Portal, right? ",
				{ text = "The what? No, not at all. I have no idea how I got here. I...\r\n\r\n...\r\n\r\n...I woke up under the Fox Tree. I thought something must have sent me here. ", player = true },
				"Weird. That's a better story than I can come up with! So, it never occurred to you that you weren't on Maple World anymore? ",
				{ text = "No, I figured that much out myself. Maple World doesn't have two moons, for starters. But, what is this #rInterdimensional Portal#k thing? Some kind of link between here and Maple World?  ", player = true },
				"I'm not really sure. It gives me the willies whenever I get near it. You were probably sent here through a hidden portal, so the real portal is probably your best bet for getting home. ",
			},
		},
	},
	[38026] = {
		finish = {
			pages = {
				"Why did you follow me? Did you... hear everything?",
			},
		},
		waiting = "I'm not in the mood to talk to you, Shade. Leave it alone. ",
	},
	[38028] = {
		start = {
			pages = {
				"I told you to wait a couple of days for me! But I guess you're busy. Are you leaving?",
			},
			yes = {
				"Here, take this scroll. You can use this to jump straight to Pantheon, and when you get there talk to #rCartalion#k. Tell him I sent ya.",
			},
			no = "Good. I wouldn't mind a buddy to chat with on my trip. ",
		},
		waiting = "Use the #bPantheon Return Scroll#k to go. Make sure you talk to #rCartalion#k, he and I are best buddies.",
	},
	[38060] = {
		finish = {
			pages = {
				"Oh, you are...",
			},
		},
	},
	[38061] = {
		start = {
			pages = {
				"Hey you, how did you get all the way up here? The Fox God should have kept outsiders like you out! Ugh, look at you with your tiny ears and no tail. Get lost! Go, before we eat you up!",
				{ text = "(What's going on here? Not even Silver remembers... Oh, no. Please, no...)", player = true },
			},
			yes = {
				{ text = "(Silver... Silver's old, so he might have just forgotten naturally. The other foxes will surely be kind.)", player = true },
			},
			no = { text = "(Everything that happened before is...happening again? Why? Surely this is a prank...)\r\n", player = true },
		},
		finish = {
			pages = {
				"You're still here? D-don't try anything funny, outsider. We'll eat you. We will!  ",
			},
		},
		waiting = "I don't know what brought you here, but there's nothing for you. Just go. ",
	},
	[38062] = {
		start = {
			pages = {
				"Moonbeam? You monster, how do you know about my granddaughter? Did she lead you here? What is she thinking... Ever since she lost her connection to the spirits, she's been a mess. She just sits by the Fox Tree, staring off into space. The others think she's possessed by a ghost. ",
				{ text = "(By the Fox Tree? Maybe Moonbeam does remember! I have to find her!)", player = true },
			},
			yes = {
				{ text = "(The #rFox Tree#k, right? The last place we were together... If it's still raining...!)", player = true },
			},
			no = { text = "(None of them remember me. Not one. But... I didn't see Moonbeam. Could she...?)", player = true },
		},
		finish = {
			pages = {
				"Who...are you?",
				{ text = "...I'm Shade. ", player = true },
				"Shade? ...What a weird name. Where are your ears? And your tail? Are you sick or something?",
				{ text = "……", player = true },
				"How...did you get here? Only foxes are allowed up here. Are you an outsider? ",
				{ text = "I came... to see my friend. ", player = true },
				"Your friend? Your friend lives around here? Is he a fox from our town? Oh, I bet you mean Tumbleweed.",
				{ text = "I left a mark of our friendship on this tree, but... Even that's gone. Everything's gone. ", player = true },
			},
		},
		waiting = "How in the world did Moonbeam lose her spirits...",
	},
	[38063] = {
		start = {
			pages = {
				"You know, you're very weird. I doubt you fit in anywhere. Maybe... I'm like you. The other foxes don't like me because I don't have a spirit of my own. I mean, I used to, but then it... disappeared. ",
				"I don't even remember it happening. I think the Fox God must have taken it away from me because I behaved so badly. So, I pray to the Fox God every day. I'm praying to become a good fox so I can have my spirit back. ",
				{ text = "...Could I make a wish, too?", player = true },
			},
			yes = {
				"Hmm... You are not a fox, so the Fox God might not grant your wish... But who knows? The Fox God is a tricky one. Couldn't hurt to try. Here, put your hands together like this, close your eyes, and say... Dear Fox God, my Fox God. Please grant my wish. My wish is...",
			},
			no = "Hmm... You are not a fox, so the Fox God might not grant your wish... ",
		},
		waiting = "Put your hands together like this and say it with your eyes closed. Dear Fox God, my Fox God. Please grant my wish.",
	},
}

local function show(npc: Npc, page: Page, ask: "next" | "ok" | "accept"): boolean
	local speaker = npc
	local text: string
	local options: Dialog = {}
	if type(page) == "string" then
		text = page
	else
		text = page.text
		options.playerSpeaks = page.player
		local id = page.speaker
		if id ~= nil then
			speaker = npc:speaker(id)
		end
	end
	if ask == "accept" then
		return speaker:askAccept(text, options)
	end
	if ask == "ok" then
		speaker:sayOk(text, options)
	else
		speaker:sayNext(text, options)
	end
	return true
end

local function showPages(npc: Npc, pages: { Page })
	for _, page in pages do
		show(npc, page, "next")
	end
end

-- The lines after the act: Next on each, OK on the last
local function closeWith(npc: Npc, lines: { Page }?)
	if lines == nil then
		return
	end
	for index, line in lines do
		show(npc, line, if index < #lines then "next" else "ok")
	end
end

-- The quest window's offer as a talk: pages, accept, start, answer
function story.offer(npc: Npc, user: User, quest: Quest): boolean
	local entry = talk[quest.id]
	local side = if entry ~= nil then entry.start else nil
	if side == nil or #side.pages == 0 then
		if not npc:askAccept(`Will you take on #b#y{quest.id}##k?`) then
			return false
		end
	else
		local pages = side.pages
		for index = 1, #pages - 1 do
			show(npc, pages[index], "next")
		end
		if not show(npc, pages[#pages], "accept") then
			local no = side.no
			if no ~= nil then
				show(npc, no, "ok")
			end
			return false
		end
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return false
	end
	if side ~= nil then
		closeWith(npc, side.yes)
	end
	return true
end

-- The quest window's end as a talk: the pages, the act, then the closing lines
function story.finish(npc: Npc, user: User, quest: Quest): boolean
	local entry = talk[quest.id]
	local side = if entry ~= nil then entry.finish else nil
	if side ~= nil then
		showPages(npc, side.pages)
	end
	if not quest:complete() then
		npc:sayOk(kRoomText)
		return false
	end
	if side ~= nil then
		closeWith(npc, side.yes)
	end
	return true
end

export type Handler = (npc: Npc, user: User, quest: Quest) -> ()

export type Step = {
	quest: number,
	start: Handler?,
	finish: Handler?,
	-- The Say.img waiting line while the quest is under way
	waiting: boolean?,
}

local function offerQuest(npc: Npc, user: User, quest: Quest)
	story.offer(npc, user, quest)
end

local function finishQuest(npc: Npc, user: User, quest: Quest)
	story.finish(npc, user, quest)
end

-- A tutorial quest whose own start or end script the quest window runs
local function questWindowOnly(npc: Npc, user: User, quest: Quest)
	npc:sayOk(`#b(Open #y{quest.id}# from the light bulb above #p{npc.id}#.)#k`)
end

-- The first step this NPC can start or end, else the first waiting line
local function runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		local state = quest.state
		local start = step.start
		if state == shade.kNotStarted and start ~= nil and quest:canStart(npc.id) then
			start(npc, user, quest)
			return true
		end
		local finish = step.finish
		if state == shade.kStarted and finish ~= nil and quest:canComplete(npc.id) then
			finish(npc, user, quest)
			return true
		end
	end
	for _, step in steps do
		if step.waiting and inProgress(user, step.quest) then
			local entry = talk[step.quest]
			local line = if entry ~= nil then entry.waiting else nil
			if line ~= nil then
				npc:sayOk(line)
				return true
			end
		end
	end
	return false
end

-- Fox Tree scene (940200011), 38004: the Fox God's blessing
local function foxGodBlessing(user: User)
	local field = user.field
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	local kit = spawnOnce(field, npcs.moonbeamKit, 204, -135)
	user:delay(pause.arrive)
	direction.talk(user, {
		{ speaker = npcs.moonbeamKit, text = "Um, Fox God? This is Shade, who will be hanging out with us. I gotta say, he has no ears or tails, but he's still pretty cool. So make sure he doesn't get eaten or anything, okay?" },
		{ player = true, text = "(It's interesting that the fox people believe in a fox god. Of course, when I say it like that it seems super obvious.)" },
		{ speaker = npcs.moonbeamKit, text = "Shade! Hey, stop fooling around and start praying to the fox god! Tell him to watch over you! Hurry!" },
		{ player = true, text = "W-watch over me... " },
	})
	user:fieldSound(shade.sound("foxgod"))
	direction.npcBalloon(user, kit, effect.foxGodStone, pause.stone, 0, 0)
	user:delay(pause.stone)
	user:fieldSound(shade.sound("blessing"))
	user:showAvatarOriented(effect.foxGodBlessing)
	user:delay(pause.blessing)
	direction.talk(user, {
		{ player = true, text = "What was that? Something shiny covered my body...!" },
		{ speaker = npcs.moonbeamKit, text = "What's the fuss? The fox god sent you his blessing. Go on, say thank you! The fox god is being very generous, giving blessings to the earless and tailless." },
		{ player = true, text = "T-thank you. Wait, so that light was the fox god's blessing? You mean to say the fox god's blessing is an actual power?" },
		{ speaker = npcs.moonbeamKit, text = "What, you thought I was joking? That thing that just went POP into your body was the #rpower of spirits#k. You can use that power now, and I'll teach you all the ins and outs of it." },
	})
	field:removeNpc(kit)
	if user:skillLevel(shade.skill.foxTrot) == 0 then
		user:teachSkill(shade.skill.foxTrot, 1, 1)
	end
	if user:skillLevel(shade.skill.spiritBond1) == 0 then
		user:teachSkill(shade.skill.spiritBond1, 1, 1)
	end
	markClear(user, ids.foxGodBlessing)
	shade.forceCompleteAndPay(user, ids.foxGodBlessing)
	user:message("You learned [Fox Trot] and [Spirit Bond 1].")
	user:delay(pause.afterScene)
	direction.finish(user)
	user:warp(fields.foxTree)
end

-- The Blue Fox Marble is worn when the secondary slot is empty
local function giveMarble(user: User): boolean
	local marble = shade.item.blueFoxMarble
	local worn = user:wornItemFor(marble)
	if worn == marble or user:hasItem(marble) then
		return true
	end
	if worn == 0 and user:wearNewEquip(marble) then
		return true
	end
	return user:exchange({ [marble] = 1 })
end

-- No marble yet, a secondary worn and no Equip slot: the marble would not fit
local function marbleBlocked(user: User): boolean
	local marble = shade.item.blueFoxMarble
	local worn = user:wornItemFor(marble)
	if worn == marble or worn == 0 or user:hasItem(marble) then
		return false
	end
	return not user:canExchange({ [marble] = 1 })
end

-- Fox Tree scene (940200011), 38011: Moonbeam gives the Shade her spirit
local function moonbeamSpirit(user: User)
	if marbleBlocked(user) then
		user:message("Make a free slot in your Equip inventory, then go to the Fox Tree again.")
		user:warp(fields.foxTree)
	end
	local field = user.field
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	local kit = spawnOnce(field, npcs.moonbeamKit, 204, -135)
	user:delay(pause.arrive)
	direction.talk(user, {
		{ speaker = npcs.moonbeamKit, text = "...Why did you follow me?" },
		{ player = true, text = "......" },
		{ speaker = npcs.moonbeamKit, text = "Dummy, this place is dangerous. It's filled with tigers all around." },
		{ player = true, text = "...I'm sorry." },
	})
	user:speaker(npcs.moonbeamKit):askMenu("Hmph, what for?", {
		"Sorry I didn't eat the raw liver",
		"Sorry I lied about eating the raw liver",
		"Sorry for getting hurt and worrying you",
	}, { noEsc = true })
	direction.talk(user, {
		{ speaker = npcs.moonbeamKit, text = "I-I don't care about you! You're stupid, and dumb, and... And you have no ears, oddly big, and you can't even hunt well! What else... " },
		{ player = true, text = "I'm sorry." },
		{ speaker = npcs.moonbeamKit, text = "You know, I was the one that got the liver for you. All by myself, from all the way in the deep parts of the forest... But why did you get these things for everyone? Getting hurt like that just for some stupid mouse tails. Shade, you dummy!" },
		{ player = true, text = "Yes, I'm sorry." },
		{ speaker = npcs.moonbeamKit, text = "...I still think you're too weak even with a spirit. You can't run, can't claw anyone, or even bite anyone with fangs. You'd have no chance against a tiger if you met one. So... I'll give you my spirit." },
	})
	user:delay(pause.short)
	user:fieldSound(shade.sound("rang"))
	direction.npcBalloon(user, kit, effect.passOnMoonbeam, pause.passOnMoonbeam, 0, 0)
	user:delay(pause.passOnMoonbeam)
	user:fieldSound(shade.sound("eunwol"))
	user:showAvatarOriented(effect.passOnShade)
	user:delay(pause.passOnShade)
	direction.talk(user, {
		{ player = true, text = "Moonbeam! What are you...!" },
		{ player = true, text = "......" },
		{ speaker = npcs.moonbeamKit, text = "I wanna start heading back first. ...I might be slower than you now. See ya!" },
	})
	field:removeNpc(kit)
	direction.talk(user, {
		{ player = true, text = "Why are you doing this to me? Maaaaan, Silver's going to be spitting fire when he finds out..." },
	})
	local level = math.max(user:skillLevel(shade.skill.swiftStrike), user:skillLevel(shade.skill.flashFist))
	user:teachSkill(shade.skill.flashFist, level, shade.skillMaster)
	user:removeSkill(shade.skill.swiftStrike)
	if not giveMarble(user) then
		user:message("Make a free slot in your Equip inventory, then go to the Fox Tree again.")
		user:delay(pause.afterScene)
		direction.finish(user)
		user:warp(fields.foxTree)
	end
	markClear(user, ids.whatDidYouDo)
	shade.forceCompleteAndPay(user, ids.whatDidYouDo)
	user:message("[Swift Strike] was upgraded to [Flash Fist].")
	user:delay(pause.afterScene)
	direction.finish(user)
	user:warp(fields.foxTree)
end

-- foxtree_direction (940200011): the 38004 and 38011 scenes
function story.foxTreeScene(user: User)
	local blessing = pending(user, ids.foxGodBlessing)
	if not shade.isShade(user) or not (blessing or pending(user, ids.whatDidYouDo)) then
		user:warp(fields.foxTree)
	end
	enterSolo(user, "shade_fox_tree", fields.foxTreeScene)
	if blessing then
		foxGodBlessing(user)
	else
		moonbeamSpirit(user)
	end
end

-- portal_foxtree (410000000 out00): the Fox Tree, or the scene due
function story.foxTreePortal(user: User)
	if shade.isShade(user) then
		if pending(user, ids.foxGodBlessing) or pending(user, ids.whatDidYouDo) then
			user:createInstance("shade_fox_tree", fields.foxTreeScene)
		end
		if isDone(user, ids.badOmen) and not isDone(user, ids.tigerProposal) then
			user:createInstance("shade_tigers", if isDone(user, ids.badSigns) then fields.nearTown2 else fields.nearTown1)
		end
		if pending(user, ids.badOmen) then
			markClear(user, ids.badOmen)
		end
		if pending(user, ids.nothingRemains) then
			markClear(user, ids.nothingRemains)
			if inProgress(user, shade.layer.tattoo) then
				user:quest(shade.layer.tattoo):forceComplete()
			end
		end
	end
	user:warp(fields.foxTree)
end

-- The 38027 promise is made and Tumbleweed's scroll not yet given
local function farewellDue(user: User): boolean
	return shade.isShade(user) and isDone(user, ids.markOfFriendship) and notStarted(user, ids.farewell)
end

-- out_foxtree (410000002 out00): the farewell scene once, else the village
function story.foxTreeExit(user: User)
	if farewellDue(user) then
		user:createInstance("shade_scene", fields.farewellScene)
	end
	user:warp(fields.foxPoint, kFoxTreePath)
end

-- The farewell crowd of 940200020, from left to right
local farewellCrowd = {
	{ id = npcs.twitch, x = -238, y = -33 },
	{ id = npcs.brook, x = -190, y = 77 },
	{ id = npcs.sally, x = -175, y = 0 },
	{ id = npcs.timber, x = -128, y = 51 },
	{ id = npcs.sceneFox, x = -61, y = 41 },
	{ id = npcs.silver, x = 84, y = 37 },
	{ id = npcs.compass, x = 174, y = 55 },
	{ id = npcs.patience, x = 241, y = 72 },
	{ id = npcs.lumps, x = 300, y = 89 },
	{ id = npcs.sniffs, x = 360, y = 103 },
}

-- direction_foxvillage (940200020): the village sees the Shade off, then 38028
function story.farewell(user: User)
	if not farewellDue(user) then
		user:warp(fields.foxPoint, kFoxTreePath)
	end
	enterSolo(user, "shade_scene", fields.farewellScene)
	local field = user.field
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	local spawned: { number } = {}
	for _, fox in farewellCrowd do
		table.insert(spawned, spawnOnce(field, fox.id, fox.x, fox.y))
	end
	user:delay(pause.arrive)
	direction.talk(user, {
		{ speaker = npcs.timber, text = "We were really getting used to having you around here..." },
		{ speaker = npcs.brook, text = "Have all three meals of the day. Especially breakfast. Foxes live to eat." },
		{ speaker = npcs.silver, text = "You're leaving this town, but don't ever forget you are one of us Pointy-Ear Foxes. Don't forget the pride of foxes. Come back anytime you like. We'll be waiting for you." },
		{ player = true, text = "Thank you for all you've done. And I will never...never forget." },
		{ speaker = npcs.twitch, text = "Shade! You sound like you're leaving forever! Come back soon, and bring yummy treats next time!" },
		{ speaker = npcs.silver, text = "Ah, old age makes me tear up about anything. But enough about me, Moonbeam won't come out of her room. She doesn't want to see you leave. And that heavy rainfall... I don't think she'll stop crying anytime soon." },
		{ player = true, text = "......" },
		{ speaker = npcs.sceneFox, text = "I still think you should wait a couple days and go with me, but I guess if you're busy that's too bad. Here, take this scroll, it will take you right to Pantheon. When you get there, talk to #rCartalion#k. Tell him you came on behalf of me and he'll take good care of you." },
	})
	removeNpcs(field, spawned)
	direction.finish(user)
	if not user:quest(ids.farewell):forceStart() then
		user:message("Make a free slot in your Use inventory, then talk to Tumbleweed for the Pantheon Return Scroll.")
	end
	user:warp(fields.foxPoint, kFoxTreePath)
end

-- eunwol_house (410000001): the 38002 tour and the 38018 gift
function story.house(user: User)
	if not shade.isShade(user) then
		return
	end
	if pending(user, ids.newName) then
		markClear(user, ids.newName)
		direction.talk(user, {
			{ player = true, text = "What happened? A house and a new name... But what happened to my friends? Are they alive? If I am, then maybe we failed to seal the Black Mage..." },
			{ player = true, text = "No. They wouldn't give up that easily. They're probably hiding out somewhere, waiting to get back together. I need to look after myself for now, and get my strength back." },
			{ player = true, text = "Level 10... It's better than nothing, but it's not the best feeling. I'll hang around and get stronger. That's the only thing I can do now." },
		})
	elseif pending(user, ids.sniffsGift) then
		markClear(user, ids.sniffsGift)
		direction.talk(user, {
			{ player = true, text = "W-what is that thing? It looks so fuzzy. I don't think I should touch it..." },
		})
	end
end

-- The 38008 gift: raw liver, then the thanks of 38009
local function liverGift(npc: Npc, user: User)
	think(npc, "What...is this? They wrapped something in this leaf. It's quite heavy and warm. Maybe a little wet, too. Something's dripping from it. Wait, this mushy texture... Is this...?")
	think(npc, "Did they seriously give me #rraw liver#k? This is my special gift? Right, something about #rbeast livers#k being the best...")
	thinkLast(npc, "Well... People eat raw fish, so maybe this isn't all that bad. I can eat this... I can... Ugh, why do my tastebuds have to put up with this?")
	markClear(user, ids.foxGift)
	if shade.forceCompleteAndPay(user, ids.foxGift) then
		user:quest(ids.thankYou):forceStart()
	end
end

-- The 38018 gift: fox ears and a tail, then the rain scene
local function earsGift(npc: Npc, user: User)
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	think(npc, "Their special gift is... #rfox ears and a tail#k? Huh. Well, um... could be worse, I guess.")
	think(npc, "I really, really don't like this, but not accepting it would be out of line. And I might as well give it a try...")
	user:forcedLook({ foxEars, foxTail })
	user:delay(pause.look)
	think(npc, "......!")
	user:forcedLook({})
	think(npc, "...No, I can't do this! Not after what I've been through. I... I like it here, but I don't want to lose who I am. I don't like this. I... I should hide this before I do anything else.")
	markClear(user, ids.sniffsGift)
	local completed = shade.forceCompleteAndPay(user, ids.sniffsGift)
	direction.finish(user)
	if completed then
		user:createInstance("shade_scene", fields.rainScene)
	end
end

-- The 38023 gift: the Foxy medal
local function medalGift(npc: Npc, user: User)
	local medal = shade.item.foxyMedal
	think(npc, "Wow, this is... really nice. This medal means they've accepted me. No more tests, no more suspicion. Is this... what having a family is like?")
	think(npc, "It's been so long. The Black Mage, the seal, Maple World. Everything feels like a dream. I've gotten used to things around here. Maybe someday I can go back to Maple World... but do I even want to?")
	if not user:canExchange({ [medal] = 1 }) then
		thinkLast(npc, "(Make a free slot in your Equip inventory, then open the gift again.)")
		return
	end
	markClear(user, ids.foxyMedal)
	if shade.forceCompleteAndPay(user, ids.foxyMedal) then
		user:exchange({ [medal] = 1 })
	end
end

-- Fox's Gift (3002013, eunwolhouse_item): the gifts of 38008, 38018 and 38023
function story.gift(npc: Npc, user: User)
	if shade.isShade(user) then
		if inProgress(user, ids.foxyMedal) then
			medalGift(npc, user)
			return
		end
		if inProgress(user, ids.sniffsGift) then
			earsGift(npc, user)
			return
		end
		if inProgress(user, ids.foxGift) then
			liverGift(npc, user)
			return
		end
	end
	thinkLast(npc, "(A gift from the foxes, wrapped in a big leaf. There's nothing more inside.)")
end

-- direction_eunwol_house (940200030): the rain, 38019 and 38903 start
function story.rainScene(user: User)
	if not (shade.isShade(user) and isDone(user, ids.sniffsGift) and notStarted(user, ids.rain)) then
		user:warp(fields.shadeHouse)
	end
	enterSolo(user, "shade_scene", fields.rainScene)
	local field = user.field
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	local sniffs = spawnOnce(field, npcs.sniffs, -512, 5)
	user:delay(pause.afterScene)
	direction.talk(user, {
		{ speaker = npcs.sniffs, text = "Shade! Something bad is happening!" },
	})
	user:forceFlip("left")
	direction.talk(user, {
		{ player = true, text = "...Well, I'm not in the best situation either... Anyway, what happened?" },
		{ speaker = npcs.sniffs, text = "I-it's raining in the town!" },
		{ player = true, text = "Rain? Hm, I guess it's the first time I've seen it rain in this town. But why is it so bad? Are there damages to the houses?" },
		{ speaker = npcs.sniffs, text = "No, no! Raining means... It means... You should hear it from the chief himself.  Hurry, go talk to him!" },
	})
	field:removeNpc(sniffs)
	user:quest(ids.rain):forceStart()
	if notStarted(user, shade.layer.sunShower) then
		user:quest(shade.layer.sunShower):forceStart()
	end
	direction.finish(user)
	user:warp(fields.shadeHouse)
end

-- 38020 is done and the Tiger Chief not yet beaten: the fight is the way on
local function tigersDue(user: User): boolean
	return shade.isShade(user) and isDone(user, ids.badOmen) and not isDone(user, ids.tigerProposal)
end

local function spawnOldTigers(field: Field)
	for _, spot in oldTigerSpots do
		field:spawnMobs(shade.mob.oldTiger, spot.x, spot.y)
	end
end

-- map940200040 (Near Town 1): 38021 starts and the Old Tigers appear
function story.nearTown1(user: User)
	if not tigersDue(user) then
		user:warp(fields.foxPoint)
	end
	local cleared = isDone(user, ids.badSigns)
	enterSolo(user, "shade_tigers", if cleared then fields.nearTown2 else fields.nearTown1)
	if cleared then
		user:warp(fields.nearTown2)
	end
	if notStarted(user, ids.badSigns) then
		user:quest(ids.badSigns):forceStart()
		spawnOldTigers(user.field)
		thinkLast(user:speaker(0), "There really are tigers around here? Moonbeam... I gotta get rid of all the #r#o9300810##k monsters first.")
	end
end

-- 940200040_east00: the way on once the Old Tigers are gone, which ends 38021
function story.nearTown1Exit(user: User)
	if user.field:mobCount(shade.mob.oldTiger) > 0 then
		user:message("Defeat the Old Tigers first.")
		return
	end
	if inProgress(user, ids.badSigns) then
		markClear(user, ids.badSigns)
		local quest = user:quest(ids.badSigns)
		if not quest:complete() then
			user:message(kRoomRetryText)
			return
		end
		shade.payExp(user, ids.badSigns)
		thinkLast(user:speaker(0), "It's my fault. I should've kept a closer eye on you... Please be safe. I'm coming to save you!")
	end
	user:warp(fields.nearTown2)
end

-- q38021e: the quest window's end of 38021 after the Old Tigers
function story.finishBadSigns(npc: Npc, user: User, quest: Quest)
	if not quest:complete() then
		npc:sayOk(kRoomText)
		return
	end
	shade.payExp(user, quest.id)
	if user.fieldId == fields.nearTown1 and user.instanceId ~= kSharedInstance then
		user:warp(fields.nearTown2)
	end
end

-- map940200050 (Near Town 2): the Tiger takes Moonbeam, 38022 starts
function story.nearTown2(user: User)
	if not tigersDue(user) then
		user:warp(fields.foxPoint)
	end
	enterSolo(user, "shade_tigers", fields.nearTown2)
	if not isDone(user, ids.badSigns) then
		user:warp(fields.nearTown1)
	end
	if not notStarted(user, ids.tigerProposal) then
		return
	end
	local field = user.field
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	local moonbeam = spawnOnce(field, npcs.sceneFox2, -600, 20)
	local tiger = spawnOnce(field, npcs.tiger, -500, 20)
	user:delay(pause.arrive)
	direction.talk(user, {
		{ speaker = npcs.moonbeamFarewell, text = "Hey, let go of me. I said, LEGGO!" },
		{ speaker = npcs.tiger, text = "You, my bride. I marry today!" },
		{ speaker = npcs.moonbeamFarewell, text = "I'm not gonna marry you! You're not even my type! If only I had my spirit, I'd take you out in one punch!" },
		{ player = true, text = "Moonbeam!" },
		{ speaker = npcs.moonbeamFarewell, text = "Shade? Oh, Shade! I was so scared! There was a tiger and he was super creepy and I couldn't do anything and it was terrible! *Sob sob*" },
	})
	user:delay(pause.short)
	direction.npcBalloon(user, tiger, effect.balloon, pause.balloon, 0, kTigerBalloonY)
	direction.balloon(user, effect.balloon, pause.balloon)
	user:delay(pause.balloon)
	direction.talk(user, {
		{ speaker = npcs.moonbeamFarewell, text = "...Anyway, save me! I don't wanna get married to this ugly tiger!" },
		{ speaker = npcs.tiger, text = "I, hurt. You, all die!" },
	})
	user:delay(pause.short)
	removeNpcs(field, { moonbeam, tiger })
	direction.finish(user)
	local proposal = user:quest(ids.tigerProposal)
	proposal:forceStart()
	proposal:setRecord("")
	field:spawnMobs(shade.mob.tigerChief, tigerChiefSpot.x, tigerChiefSpot.y)
end

-- A fresh copy refills its fight, a won fight writes the record
function story.tigersEntered(instance: Instance, user: User, fieldId: number)
	if fieldId == fields.nearTown1 then
		if pending(user, ids.badSigns) and not instance.state.oldTigersDown and instance:mobCount(fieldId, shade.mob.oldTiger) == 0 then
			for _, spot in oldTigerSpots do
				instance:spawnMobs(fieldId, shade.mob.oldTiger, spot.x, spot.y)
			end
		end
		return
	end
	if fieldId ~= fields.nearTown2 or not pending(user, ids.tigerProposal) then
		return
	end
	if instance.state.chiefDown then
		markClear(user, ids.tigerProposal)
		user:message("Moonbeam is safe. Talk to her.")
	elseif instance:mobCount(fieldId, shade.mob.tigerChief) == 0 then
		instance:spawnMobs(fieldId, shade.mob.tigerChief, tigerChiefSpot.x, tigerChiefSpot.y)
	end
end

-- Hooks have no user, so the Chief's fall re-enters the field
function story.tigersMobDied(instance: Instance, templateId: number, fieldId: number)
	if templateId == shade.mob.oldTiger and instance:mobCount(fieldId, shade.mob.oldTiger) == 0 then
		instance.state.oldTigersDown = true
	elseif templateId == shade.mob.tigerChief then
		instance.state.chiefDown = true
		instance:setTimer(kChiefTimer, kChiefTimerSeconds)
	end
end

function story.tigersTimer(instance: Instance, name: string)
	if name == kChiefTimer then
		instance:warpAll(fields.nearTown2)
	end
end

-- q38022e: Moonbeam is rescued, the rain stops and the Shade walks her home
function story.finishTigerProposal(npc: Npc, user: User, quest: Quest)
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	direction.talk(user, {
		{ player = true, text = "Are you okay? Are you hurt?" },
		{ speaker = npc.id, text = "Ooh, my whole body aches! Here, and here, and here!" },
		{ player = true, text = "You... don't have a scratch on you." },
		{ speaker = npc.id, text = "I... I must be bleeding internally! Oh, the foxmanity! I need to get back to town for treatment! Thanks for nothing, you big jerk!" },
	})
	if not quest:complete() then
		direction.finish(user)
		npc:sayOk(kRoomText)
		return
	end
	shade.payExp(user, quest.id)
	if inProgress(user, shade.layer.sunShower) then
		user:quest(shade.layer.sunShower):forceComplete()
	end
	direction.talk(user, {
		{ player = true, text = "...Did I say something wrong again? I wish she'd tell me what I did wrong. I'm glad she's okay, at least." },
	})
	direction.finish(user)
	user:warp(fields.foxPoint, kVillageEast)
end

-- q38011s: Moonbeam sees the wounds and runs to the Fox Tree
function story.offerWhatDidYouDo(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Hey, what happened to you? Look at all those scratches!")
	think(npc, "Oh, these? The Balloon Mice put up a fight. Their tails made good gifts for everyone, though.")
	npc:sayNext("You got hurt like that... for some stupid mouse tails? You... You DUMMY!")
	if not npc:askAccept("(Moonbeam stormed off toward the #bFox Tree#k. What did you do wrong? Follow her?)", { playerSpeaks = true }) then
		thinkLast(npc, "(Maybe she needs a minute to calm down.)")
		return
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return
	end
	thinkLast(npc, "(She went to the #bFox Tree#k. Take the path at the center of the village.)")
end

-- Compass's paw stamp test: question, choices, the right choice
local quiz = {
	{
		question = "First question. What did the village give you to celebrate your first hunt?",
		choices = { "Brown Rice Cakes", "Fox ears and a tail", "A Fox Marble", "Mouse tails", "Raw liver" },
		answer = 4,
	},
	{
		question = "Second question. Who watches over every Pointy-Ear Fox from the day it is born?",
		choices = { "Chief Silver", "The Fox God", "Moonbeam", "Tumbleweed" },
		answer = 1,
	},
	{
		question = "Last question. Where does a Pointy-Ear Fox's power come from?",
		choices = { "The spirits", "Its tail", "Raw liver", "The two moons" },
		answer = 0,
	},
}

-- q38014s: Compass's quiz, start and end in one talk
function story.offerCompassStamp(npc: Npc, user: User, quest: Quest)
	npc:sayNext("So you're the one everyone's talking about. I'm the village teacher. My test is simple: three questions about our village. Get one wrong, and you start over.")
	if not npc:askAccept("Are you ready to begin?") then
		npc:sayOk("Study up, then. A fox who doesn't know his own village is no fox at all.")
		return
	end
	for _, entry in quiz do
		if npc:askMenu(entry.question, entry.choices) ~= entry.answer then
			npc:sayOk("Wrong! Go and learn about the village, then come back to me.")
			return
		end
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return
	end
	if not shade.forceCompleteAndPay(user, quest.id) then
		npc:sayOk(kRoomText)
		return
	end
	npc:sayOk("Well done! You know more than #p3002001# ever will. Here is my paw stamp. #r#p3002009##k has your next test.\r\n                                                                 #fUI/DialogImage.img/quest/0")
end

-- q38024s: Moonbeam runs off crying when asked about the news
function story.offerDownLow(npc: Npc, user: User, quest: Quest)
	think(npc, "Moonbeam, everyone in town is acting strange. Did something happen?")
	npc:sayNext("N-nothing happened! Why would you even ask that? Everything is totally, completely normal! *Sniff*")
	if not npc:askAccept("(Moonbeam ran off in tears. Something is going on, but why won't she tell you? Ask everyone in town?)", { playerSpeaks = true }) then
		return
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return
	end
	thinkLast(npc, "(Ask #b#p3002007##k, #b#p3002009##k, #b#p3002008##k and #b#p3002001##k what's going on.)")
end

-- q38024_midNPC4: Lumps knows something, but will not be the one to say it
function story.lumpsDownLow(npc: Npc, user: User)
	npc:sayNext("M-me? I don't know anything! Nope! Nothing at all!")
	npc:sayNext("...Okay, okay, I know SOMETHING. But if I tell you, Moonbeam will clobber me. You should hear it from her.")
	npc:sayOk("Or ask Chief #b#p3002005##k. He always gives a straight answer. Mostly.")
end

-- q38026s: the Shade wants Moonbeam at ease before going home
function story.offerAtEase(npc: Npc, user: User, quest: Quest)
	think(npc, "A way back to Maple World... I've waited so long for this. But Moonbeam...")
	if not npc:askAccept("Maybe if I show her I can take care of myself, she won't worry so much. (Bring #b10 #t4009228#s#k and defeat #b#o2400208#s#k and #b#o2400209#s#k.)", { playerSpeaks = true }) then
		thinkLast(npc, "(...I'm not ready to face her yet.)")
		return
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return
	end
	thinkLast(npc, "(The #b#m410000050##k and #b#m410000051##k are to the east of the village.)")
end

-- q38027s: the promise under the Fox Tree, the tattoo of 38901
function story.offerMarkOfFriendship(npc: Npc, user: User, quest: Quest)
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	direction.talk(user, {
		{ speaker = npc.id, text = "Y'know, I always knew. That you'd be leaving someday. Your scent is of the winds." },
		{ player = true, text = "......" },
		{ speaker = npc.id, text = "I gave you my spirit because... Because I didn't want you to leave. You promised that you'd be by my side to protect me. So. So..." },
		{ player = true, text = "...I had a friend. The first person to ever lend a hand to me. I told him I didn't have a reason to live, and he told me I don't have a reason to die, either. He also promised we'd get through the tough times together." },
		{ player = true, text = "Before I... came here, his face was the last one I saw. He's probably in pain. Thinking that I'm gone. And he probably feels like it's his fault." },
		{ speaker = npc.id, text = "......" },
		{ player = true, text = "I must go back. To those who are waiting for me. To those in pain. I must go tell them I'm alive, and to protect the world we love. And when that's all over... I'll come back." },
		{ speaker = npc.id, text = "...I'm your friend too, right? I'm important too, right? Like them?" },
		{ player = true, text = "Of course." },
		{ speaker = npc.id, text = "Us foxes call those companions. You and I are companions, so you have to come back. I'll miss you so much. It's gonna be so hard on me. So come back soon, okay?" },
		{ speaker = npc.id, text = "Wait, you're stupid so you might forget all this. Here..." },
	})
	user:delay(pause.short)
	user:showDirectionEffect(shade.effect.tattoo, pause.tattoo, 0, -54)
	user:delay(pause.tattoo)
	if notStarted(user, shade.layer.tattoo) then
		user:quest(shade.layer.tattoo):forceStart()
	end
	user:delay(pause.afterScene)
	direction.talk(user, {
		{ speaker = npc.id, text = "This is a mark of companionship. We made our promise under the Fox Tree, so you have to keep your promise. Otherwise the fox god is gonna be really mad!" },
		{ speaker = npc.id, text = "Ah! I'm really hungry all of a sudden. I'm gonna head home first. Catch me if you can, slowpoke!" },
	})
	if not quest:start() or not shade.forceCompleteAndPay(user, quest.id) then
		direction.finish(user)
		npc:sayOk(kRoomText)
		return
	end
	direction.talk(user, {
		{ player = true, text = "The rain... It's not stopping." },
	})
	direction.finish(user)
end

-- Pantheon Return Scroll (2432316): completes 38028 as it warps
function story.useScroll(npc: Npc, user: User, item: Item)
	local farewell = user:quest(ids.farewell)
	if not shade.isShade(user) or farewell.state ~= shade.kStarted then
		npc:sayOk("The scroll has lost its power.", { playerSpeaks = true })
		return
	end
	if not npc:askAccept("Want to go to Pantheon now?\r\n\r\n#r(You will be moved to Pantheon right away if you accept.)#k", { playerSpeaks = true }) then
		return
	end
	markClear(user, ids.farewell)
	if not farewell:forceComplete() then
		return
	end
	user:exchange({ [item.id] = -1 })
	user:warp(fields.pantheon)
end

-- q38030e: back in Maple World, the 2nd job advancement
function story.finishTheReturn(npc: Npc, user: User, quest: Quest)
	if user.job == shade.job.first and user.level < shade.level.secondJob then
		npc:sayOk(`(The spirits stir, but you are not strong enough yet. Come back at level {shade.level.secondJob}.)`, { playerSpeaks = true })
		return
	end
	if not quest:complete() then
		npc:sayOk(kRoomText)
		return
	end
	if user.job == shade.job.first then
		user:setJob(shade.job.second)
	end
	thinkLast(npc, "(Maple World at last. The spirits answer more strongly than before. Whatever happened while I was gone, I'm ready to face it.)")
end

-- q38060s: forgotten by Maple World, the Shade goes home to Fox Point
function story.offerEverybodyKnows(npc: Npc, user: User, quest: Quest)
	think(npc, "Luminous has confirmed my worst fears. I've been completely forgotten by Maple World. Is there any reason for me to stay, then?")
	if not npc:askAccept("Fox Point Village... At least there's one place where people know my name. Silver, Moonbeam... They'll remember me.\r\n\r\n#r(You will be moved to Fox Point Village right away if you accept.)#k", { playerSpeaks = true }) then
		thinkLast(npc, "But what about the Black Mage? Even if I...don't exist, I can still fight...")
		return
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return
	end
	user:warp(fields.foxPoint)
end

-- Fox God (3002015, fox_god): the wish of 38063
function story.foxGod(npc: Npc, user: User)
	if not (shade.isShade(user) and pending(user, ids.lastGift)) then
		thinkLast(npc, "(The Fox God's shrine. Every Pointy-Ear Fox is born under its watchful gaze.)")
		return
	end
	local moonbeam = user.field:findNpc(npcs.moonbeamTree)
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	direction.talk(user, {
		{ player = true, text = "Dear Fox God, my Fox God. Please grant my wish." },
		{ player = true, text = "My wish is... Give Moonbeam her spirits back. They were always hers." },
	})
	user:fieldSound(shade.sound("foxgod"))
	if moonbeam ~= 0 then
		direction.npcBalloon(user, moonbeam, effect.foxGodStone, pause.stone, 0, 0)
	end
	user:delay(pause.stone)
	user:showAvatarOriented(effect.passOnShade)
	user:delay(pause.passOnShade)
	markClear(user, ids.lastGift)
	direction.talk(user, {
		{ player = true, text = "(The spirits stir... and settle back into me. They will not leave. Did they forget her, too?)" },
		{ speaker = npcs.moonbeamTree, text = "Did it work? Hmm... I guess the Fox God doesn't listen to outsiders either. Don't feel bad. I'm used to it." },
	})
	direction.finish(user)
end

-- Tumbleweed after 38030: the way out of Fox Point, which has no Map.wz exit
local function offerWayOut(npc: Npc, user: User): boolean
	if not (shade.isShade(user) and isDone(user, ids.theReturn)) then
		return false
	end
	if npc:askYesNo("Big world, many places to go to. I know a shortcut to #bMaple World#k. Want me to take you to #b#m100000000##k?") then
		user:warp(fields.henesys, kHenesysGate)
	end
	npc:sayOk("Suit yourself. I just go wherever.")
	return true
end

local steps: { [number]: { Step } } = {
	[npcs.moonbeam] = {
		{ quest = ids.humanLegs, finish = finishQuest },
		{ quest = ids.strangeLand, start = offerQuest },
		{ quest = ids.hunting1, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.hunting2, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.hunting3, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.foxGift, start = offerQuest, waiting = true },
		{ quest = ids.whatDidYouDo, start = story.offerWhatDidYouDo },
		{ quest = ids.honoraryFox, start = offerQuest, finish = finishQuest },
		{ quest = ids.downLow, start = story.offerDownLow },
	},
	[npcs.silver] = {
		{ quest = ids.strangeLand, finish = finishQuest },
		{ quest = ids.newName, start = questWindowOnly, finish = finishQuest },
		{ quest = ids.neighborhood, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.foxGodBlessing, start = offerQuest, waiting = true },
		{ quest = ids.thankYou, finish = finishQuest, waiting = true },
		{ quest = ids.giftThatCounts, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.pawStamps, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.sniffsGift, start = offerQuest, waiting = true },
		{ quest = ids.rain, finish = finishQuest },
		{ quest = ids.badOmen, start = offerQuest, waiting = true },
		{ quest = ids.foxyMedal, start = offerQuest, waiting = true },
		{ quest = ids.downLow, finish = finishQuest, waiting = true },
		{ quest = ids.tumbleweed, start = offerQuest },
		{ quest = ids.everybodyKnows, finish = finishQuest },
		{ quest = ids.forgotten, start = offerQuest, finish = finishQuest, waiting = true },
		{ quest = ids.nothingRemains, start = offerQuest, waiting = true },
	},
	[npcs.compass] = {
		{ quest = ids.compassStamp, start = story.offerCompassStamp },
	},
	[npcs.timber] = {
		{ quest = ids.timberStamp, start = offerQuest, finish = finishQuest, waiting = true },
	},
	[npcs.patience] = {
		{ quest = ids.patienceStamp, start = offerQuest, finish = finishQuest, waiting = true },
	},
	[npcs.brook] = {
		{ quest = ids.brookStamp, start = offerQuest, finish = finishQuest, waiting = true },
	},
	[npcs.tumbleweed] = {
		{ quest = ids.tumbleweed, finish = finishQuest },
		{ quest = ids.farewell, start = offerQuest, waiting = true },
	},
	[npcs.moonbeamTree] = {
		{ quest = ids.spiritualPower1, start = questWindowOnly },
		{ quest = ids.spiritualPower2, start = questWindowOnly, finish = questWindowOnly },
		{ quest = ids.spiritualPower3, start = questWindowOnly, finish = finishQuest },
		{ quest = ids.atEase, finish = finishQuest, waiting = true },
		{ quest = ids.markOfFriendship, start = story.offerMarkOfFriendship },
		{ quest = ids.nothingRemains, finish = finishQuest, waiting = true },
		{ quest = ids.lastGift, start = offerQuest, waiting = true },
	},
}

-- String.wz d0 (else n0) of each Fox Point NPC, for a talk with no step
local idle: { [number]: string } = {
	[npcs.moonbeam] = "Grandpa thinks I'm still just a kit. ",
	[npcs.lumps] = "It's weird. The more I eat, the hungrier I get!",
	[npcs.sally] = "Lumps, you're a lazy butt!",
	[npcs.sniffs] = "How can you hear if you don't have ears?",
	[npcs.twitch] = "Wanna eat some lizards? ",
	[npcs.silver] = "My granddaughter is such a troublemaker. ",
	[npcs.compass] = "You want to hear a story? Okay. A long, long time ago...",
	[npcs.timber] = "I have four little ones to feed. I don't have time to stand around a gab!",
	[npcs.brook] = "I should go to the grocery store tomorrow. Ugh, so much to do!",
	[npcs.patience] = "I'm new to this wife business. I still don't know how to raise kids. ",
	[npcs.tumbleweed] = "Shall we head to Maple World next time?",
	[npcs.moonbeamTree] = "Fox God, Fox God... Please, grant my wish. My wish is...",
}

-- QuestEx NpcSpeech holds npc * 10 + order per talked entry, joined by /
local kNpcSpeechKey = "NpcSpeech"
local kNpcSpeechOrderBase = 10

-- 38003 at Silver: a lost Altair piece is given again
local function retryNeighborGifts(npc: Npc, user: User): boolean
	if not inProgress(user, ids.neighborhood) then
		return true
	end
	local talked = user:questEx(ids.neighborhood, kNpcSpeechKey)
	for entry in string.gmatch(talked, "%d+") do
		local value = tonumber(entry)
		if value ~= nil then
			local neighbor = math.floor(value / kNpcSpeechOrderBase)
			local gift = tutorial.neighborGift[neighbor]
			local missing = gift ~= nil and not user:hasItem(gift) and not user:isWearing(gift)
			if missing and not tutorial.giveNeighborGift(user, neighbor) then
				npc:sayOk("Make some room in your Equip inventory first. One of your neighbors still has a housewarming gift for you.")
				return false
			end
		end
	end
	return true
end

-- A Fox Point NPC: Shade quest steps, Tumbleweed's way out, idle line
function story.npcTalk(npc: Npc, user: User): boolean
	if npc.id == npcs.silver and shade.isShade(user) and not retryNeighborGifts(npc, user) then
		return true
	end
	local list = steps[npc.id]
	if list ~= nil and shade.isShade(user) and runSteps(npc, user, list) then
		return true
	end
	if npc.id == npcs.tumbleweed and offerWayOut(npc, user) then
		return true
	end
	local line = idle[npc.id]
	if line == nil then
		return false
	end
	npc:sayOk(line)
	return true
end

return story
