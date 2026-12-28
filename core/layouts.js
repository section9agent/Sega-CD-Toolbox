'use strict';
// Ready-made menu layouts. `style` picks a page design that only the 32X can draw.
const MUSIC=[ {id:'classic',name:'Classic',set:{}}, {id:'mirror',name:'Mirror',set:{artx:23,arty:4,infx:2,infy:4,lstx:2,lsty:4,timx:2,timy:19}}, {id:'top',name:'Meters On Top',set:{vux:4,vuy:2,arty:10,infy:10,lsty:10,timy:25}}, {id:'flip',name:'Upside Down',set:{vux:4,vuy:2,artx:23,arty:10,infx:2,infy:10,lstx:2,lsty:10,timx:2,timy:25}}, {id:'list',name:'Just The Songs',set:{flags:2,infx:2,infw:36,lstx:2,lstw:36,timx:2}}, {id:'clean',name:'No Meters',set:{flags:1,arty:6,infy:6,lsty:6,timy:21}},
 {id:'spot',name:'Spotlight',style:1,set:{vustyle:1,flags:1}}, {id:'third',name:'Lower Third',style:2,set:{vustyle:2}}, {id:'deck',name:'Side Deck',style:3,set:{vustyle:3}} ];
const VIDEO=[ {id:'classic',name:'Classic',set:{}}, {id:'mirror',name:'Mirror',set:{artx:23,arty:4,lstx:2,lsty:4,lsth:16,infx:26,infy:21,timy:24}}, {id:'low',name:'Low Rider',set:{artx:2,arty:8,lstx:20,lsty:8,lsth:16,infx:6,infy:25,timy:24}},
 {id:'spot',name:'Spotlight',style:1,set:{vustyle:1}}, {id:'third',name:'Lower Third',style:2,set:{vustyle:2}}, {id:'deck',name:'Side Deck',style:3,set:{vustyle:3}} ];
module.exports={music:MUSIC,video:VIDEO};
