--!strict
-- Making a Bigger Saddle (22407), end script, Kenta (2060005): the act takes the fee and teaches 80001317
local story = require("lib/evan_story")

story.finish(npc, quest, {
	"You brought all the materials! I'll start making your saddle right away.",
	"A beautiful saddle has been completed that is flexible enough to let the animal move yet strong enough to protect the rider.",
}, "However, there is a limit to the flexibility of this saddle. If the Dragon gets too big, the saddle might not be able to handle it. If that happens, you'll have to come back and order a new one.", "Did you forget what the materials were? #b2 #t4032476#s#k from the Shipwreck Treasure Chests of Aqua Road, and #b2 pieces of #t4032477##k, the specialty of #m251000000#. I will make you the saddle when you bring me all those materials along with a fee of #b30 million mesos#k.")
