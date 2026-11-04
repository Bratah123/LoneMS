--!strict
-- Huey (1058001), Perion: Stealing the Goods (2619). Npc.wz hides him, so Ryden can run the same job
local dualBlade = require("lib/dual_blade")

local stealing = user:quest(dualBlade.quest.stealingTheGoods)
if stealing.state == dualBlade.kNotStarted and dualBlade.isStarted(user, dualBlade.quest.investigatingThePackage) then
	npc:sayNext("PACKAGES! PACKAGES! Where are the packages from Victoria? They're late! LATE! AND WHO ARE YOU?! Sorry! Didn't mean to yell.")
	dualBlade.offerLostPackages(npc, user)
	return
end
if stealing.state == dualBlade.kStarted then
	if dualBlade.returnLostPackages(npc, user) then
		npc:sayOk("All right, get this package to the Dark Lord. I'll stay here and count. Package one (I love you), package two (I love you as well)...")
	end
	return
end
npc:sayOk("Arggh!! I'm sooo busy! And why do I get piled with even more stuff when I'm so busy?!")
