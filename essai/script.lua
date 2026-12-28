-- fausse MPC : 20 pistes, 10 scenes ; verifie les deplacements
local T=0;local function V(v)return{value=v,listen=function()end}end
local function souple(t)return setmetatable(t or{},{__index=function(_,k)return nil end})end
local pistes={Count=V(20)};for i=0,19 do pistes[i]={Name=V("P"..i+1),Colour=V(0xff0000),Mute=V(false),Solo=V(false),RecArm=V(false),Volume=V(.5),VolumeDB=V(-3)}end
local place={};local case={State=V(1),Colour=V(0),Selected=V(false)}
local ligne=setmetatable({},{__index=function()return case end})
mpc={tracks={normalTracks=pistes,currentTrack={Index=V(0),Name=V("P1"),Colour=V(0)}},clipMatrix={GetRows=function()return 10 end},engineMode={CurrentPopup=V(""),CurrentMode=V("Main Mode")},ui={ShowTUIFeedback=function()end},controlSurface=souple(),sequencer=souple(),project=souple()}
local env={};s25mpc={timer={Now=function()return T end,Start=function()end,Stop=function()end},midiOut={SendMIDISysex=function(s)if s:byte(3)==2 then env.tete={s:byte(4,-1)}end end,SendMIDICC=function()end},mappings={script={AddCCToScript=function()end,RemoveCCToScript=function()end}},
 clipMatrixAperture={SetFollowsTUI=function()end,SetColumns=function(n)place.n=n end,SetRows=function()end,MoveTo=function(c,r)place.c,place.r=c,r end,clipProperties=setmetatable({},{__index=function()return ligne end})}}
print=function()end;dofile(arg[1]);local dire=io.write
local function t(ms)for _=1,ms//25 do T=T+25;s25mpc.HandleTimer()end end
local function cc(c,v)s25mpc.HandleMIDICC(15,c,v);t(400)end
s25mpc.OnLoad();t(6000);cc(64,1);t(6000);cc(68,1);cc(67,1);t(1000)
local function ok(c,r,m)local h=env.tete;assert(place.c==c and place.r==r+1,m.." place "..place.c..","..place.r);assert(h[7]==c and h[2]==r and h[5]==37,m.." entete "..table.concat(h,","));dire("OK ",m," : piste ",c+1,", scene ",r+1,"\n")end
ok(0,0,"depart");cc(61,1);ok(1,0,"piste +1");cc(61,127);ok(9,0,"piste +8");cc(60,1);ok(8,0,"piste -1");cc(60,127);ok(0,0,"piste -8");cc(60,1);ok(0,0,"butee gauche")
for i=1,15 do cc(61,1)end;ok(12,0,"butee droite : 13 a 20");cc(63,1);cc(63,1);ok(12,2,"scene +2");cc(63,127);ok(12,8,"scene +6");cc(62,127);cc(62,127);ok(12,0,"retour en haut")
cc(68,1);cc(55,16);for i=1,3 do cc(60,1)end;ok(9,0,"grille de 16, piste -3");cc(60,127);ok(0,0,"grille de 16, une page");assert(place.n==16)
