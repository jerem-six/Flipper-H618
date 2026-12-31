.text
.p2align 4
.hidden forest_objects
.global forest_objects
.type forest_objects,%function
forest_objects:
 stp x1,x30,[sp,#-16]!
 mov x0,x29
 mov x1,x28
 bl skip_far
 ldp x1,x30,[sp],16
 ldr w27,[x29,56]
 add w27,w27,1
 ldr w26,[x29,60]
 add w26,w26,10
 ldr w25,[x29,860]
 add x1,x1,20
 br x1
.size forest_objects,.-forest_objects
