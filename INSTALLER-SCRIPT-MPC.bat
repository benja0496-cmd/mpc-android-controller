@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
echo Installe sur la MPC le script de l'application Android, dans Devices/S25MPC.
echo Les reglages de la MPC ne sont pas touches.
echo MPC allumee et sur le Wi-Fi. Sauvegarde ton projet avant.
echo.
echo Installs the Android app's script on the MPC. MPC settings are not changed.
echo MPC on and on the Wi-Fi. Save your project first.
echo.
set "IP="
if exist adresse-mpc.txt set /p IP=<adresse-mpc.txt
if defined IP echo Adresse de la MPC, Entree pour garder / MPC address, Enter to keep : !IP!
if not defined IP echo Adresse de la MPC sur le Wi-Fi / MPC address on the Wi-Fi, ex. 192.168.1.50
set /p "IP=> "
if not defined IP goto fin
>adresse-mpc.txt echo !IP!
set "NOM="
if exist nom-telephone.txt set /p NOM=<nom-telephone.txt
if defined NOM echo Nom Bluetooth du telephone, Entree pour garder / Phone Bluetooth name, Enter to keep : !NOM!
if not defined NOM echo Nom Bluetooth du telephone, exactement comme dans les reglages Android
echo Phone Bluetooth name, exactly as in the Android settings
set /p "NOM=> "
if not defined NOM goto fin
>nom-telephone.txt echo !NOM!
set "N64="
for /f %%A in ('powershell -NoProfile -Command "[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($env:NOM.Trim()))"') do set "N64=%%A"
if not defined N64 goto fin
echo.
echo Mot de passe de la MPC, compte root en SSH / MPC password, root account over SSH
echo.
ssh -o StrictHostKeyChecking=accept-new root@%IP% "export N64=%N64%; tr -d '\r' | sed '1,/^#DEBUT/d' > /tmp/s25mpc.sh; sh /tmp/s25mpc.sh < /dev/null" < "%~f0"
if errorlevel 1 (echo ECHEC : rien n est installe. / FAILED: nothing was installed.) else (echo Eteins puis rallume maintenant la MPC. / Now turn the MPC off and on.)
echo.
:fin
pause
exit /b
#DEBUT
dec64() { if which base64 >/dev/null 2>&1; then base64 -d; else openssl base64 -d -A; fi; }
NOM=$(printf %s "$N64" | dec64); case "$NOM" in ""|*,*) echo "Nom de telephone vide ou avec une virgule : rien de change."; exit 1;; esac
D="${D:-/nvme/MPC Documents/Devices}"
[ -d "$D" ] || { echo "Dossier Devices introuvable : rien de change."; exit 1; }
mkdir -p "$D/S25MPC" && cd "$D/S25MPC" || exit 1
cat > lua.neuf <<'FIN_LUA'
-----------------------------------------------------------------------------------------------
-- s25mpc.lua  -  v3.7  Telephone S25, copie du script NanoPi (MPC Live III, 3.11)
-- Pages : 1 CLIPS, 2 Q-LINK, 3 MIXER, 4 VUES, 5 LECTURE. Le script ne travaille que pour la page affichee.
--
-- Carte -> script, canal 16 :
--   0..47 clip   48..53 scene   54 clip 0..95 (48..95 = pistes 9 a 16)   55 grille 8 ou 16 pistes   56 nouveau clip   57 selectionner   58 supprimer   60/61 pistes -/+ (valeur 1 : une, sinon une page)   62/63 scenes, pareil   64 page ouverte (valeur = page)
--   65 pages MPC fermees   66 tout arreter   67 SysEx bien recu   68 toujours la   70 vue   71 commande
--   72 parametre des faders   73 choisir piste   74 mute   75 solo   76 arm   80..87 fader (112..119 = bits bas)
--   90..105 Q-Link tourne   106 Q-Link touche   107 piste -/+   108 preset -/+   109 tempo -/+   78 mixeur 8 ou 16 pistes
--   page MIXER : faders 9..16 = 90..97 (98..105 = bits bas)
-- Script -> carte : trames 7D 4E type ... en SysEx, ou en CC sur le canal 15 si le SysEx ne passe pas.
-- Le canal 1 a 14 (sliders, boutons, XY) n'est pas touche : il va a la MPC / MIDI Learn.
-----------------------------------------------------------------------------------------------
local NAME, OUT, CH, CH_OUT = "s25mpc", 0, 15, 14
local COLS, ROWS = 8, 6
local ROW_BASE   = 1        -- les rangees de clips de la MPC commencent a 1
local TICK_MS    = 25
local SETTLE_MS  = 5000     -- attente apres l'ouverture d'un projet
local ALIVE_MS   = 7000     -- sans nouvelles de la carte : le script se met en pause
local LAST_CC    = 119
local LIRE_PRESET = false   -- nom du preset sur la page LECTURE : interroge le plugin en boucle, coupe par prudence

-- Fenetres : nom officiel MPC 3.11, bouton de secours si la vue ne change pas
local VUES = {
    [0] = { "Main Mode", "main" }, { "Arrange", "arrange" }, { "Clip Matrix", "matrix" }, { "Clip Editor" },
    { "Grid View", "grid" }, { "List Edit" }, { "Track Edit" }, { "Track Mixer", "mix" }, { "Pad Mixer", "padMixer" },
    { "XYFX", "xyfx" }, { "Step Sequencer", "stepSeq" }, { "Track View" }, { "Track Mute", "trackMute" },
    { "Pad Mute", "padMute" }, { "Sample Edit", "sampleEdit" }, { "Sampler", "sampler" }, { "Looper" },
    { "Browser", "browser" }, { "Sounds", "sounds" }, { "Q-Link Edit" }, { "MIDI Learn" }, { "MIDI Control" },
    { "Song", "song" }, { "Arpeggiator" },
}
local VUE_DE = {}
for i = 0, #VUES do VUE_DE[VUES[i][1]] = i end

local page, lastSeen, settleAt, sysOK, helloAt, tick = 0, 0, 0, false, 0, 0
local col0, row0, param = 0, 0, 0
local errs = 0
local want, sent, ordre, connu = {}, {}, {}, {}   -- trames voulues / envoyees, par cle
local curseur, ccFile = 0, {}
local cells, cellSent, toRead = {}, {}, {}
local placer, compte, rouvre, lireClip = true, false, nil, 0
local vueVoulue, vueA = nil, nil                -- derniere vue demandee, heure du dernier changement   -- travail remis au prochain passage sans risque
local fin, vueAttend = {}, nil
local mixAppuis = 0                             -- appuis sur Mixeur pistes pas encore traites
local mixK, mixA = 0, nil                       -- page du mixeur demandee, appui en attente
local voies, moitie = 8, 0                      -- pistes affichees dans le mixeur, moitie a lire
local verif                                    -- controle, un peu plus tard, que la MPC a bien obei
local clipChoisi                               -- case du clip selectionne sur la MPC
local cv, rates, clipNeuf, clipOte = 8, 0, nil, nil                           -- pistes affichees dans la grille de clips, lectures ratees a droite
local qTour, qPos, qRelire, qMoitie = {}, {}, {}, 8

local function now() return s25mpc.timer.Now() end
-- Now() est sur 32 bits signes et peut etre negatif : toujours comparer par difference
local function depuis(a) return (now() - a) & 0xFFFFFFFF end
local function pasEncore(a) return ((a - now() + 0x80000000) & 0xFFFFFFFF) - 0x80000000 > 0 end
local function ap() return s25mpc.clipMatrixAperture end
local function say(a, b) pcall(mpc.ui.ShowTUIFeedback, a, b or "") end
local nlog = 0
local function journal(...)                         -- visible par journalctl sur la MPC, 40 lignes au plus
    if nlog < 40 then nlog = nlog + 1; pcall(print, "[s25mpc]", ...) end
end
local function report(w, e) errs = errs + 1; journal("ERREUR", w, tostring(e)); if errs <= 3 then say("S25 ERREUR " .. w, tostring(e)) end end
local traceA
local function trace(...)                           -- boite noire : derniere action avant un plantage
    if traceA and depuis(traceA) < 250 then return end
    traceA = now(); pcall(print, "[s25mpc] >", ...)
end
local function etape(...) pcall(print, "[s25mpc] .", ...) end     -- operation rare et importante, toujours notee
local function lire(f, d) local ok, v = pcall(f); if ok and v ~= nil then return v end; return d end
local function entier(v, d) return math.tointeger(math.floor(tonumber(v) or d or 0)) or d or 0 end
local function borne(v, a, b) if v < a then return a elseif v > b then return b end return v end
local chargeA, nbLu, nbA = 0, 0, nil
local function trackCount()
    local n = entier(lire(function() return mpc.tracks.normalTracks.Count.value end, 0))
    if n > 0 then return n end
    if not nbA or depuis(nbA) > 3000 then                                  -- Count peut rester a 0 (script charge au demarrage) : compter les noms
        nbA, nbLu = now(), 0
        while nbLu < 128 do
            local i = nbLu
            local nom = lire(function() return mpc.tracks.normalTracks[i].Name.value end, "")
            if nom == "" then break end
            nbLu = nbLu + 1
        end
    end
    return nbLu
end
-- Une fenetre ouverte sur la MPC : certains appels peuvent faire planter MPC (nouveau projet, chargement...)
local GRAVE = { "project", "load", "save", "new", "import", "export", "delete", "clear", "remove", "template", "overwrite", "replace" }
local popup = ""
local function fenetre()                            -- nil : rien d'ouvert ; 1 : fenetre simple ; 2 : projet, on ne touche a rien
    local f = lire(function() return mpc.engineMode.CurrentPopup.value end)
    if type(f) ~= "string" or f == "" or f == "No Popup" then return nil end
    popup = f; f = f:lower()
    for _, m in ipairs(GRAVE) do if f:find(m, 1, true) then return 2 end end
    return 1
end
local function currentIndex() return entier(lire(function() return mpc.tracks.currentTrack.Index.value end, -1), -1) end

local function clean(s, n)                         -- texte en 7 bits, n lettres
    s = tostring(s or "")
    s = s:gsub("\195[\160-\165]", "a"):gsub("\195[\168-\171]", "e"):gsub("\195[\172-\175]", "i")
    s = s:gsub("\195[\178-\182]", "o"):gsub("\195[\185-\188]", "u"):gsub("\195\167", "c"):gsub("\195\137", "E")
    s = s:gsub("\194\176", " deg"):gsub("\226\136\158", "inf"):gsub("[\128-\255]+", "?"):gsub("%c", " ")
    return s:sub(1, n)
end
local function col2(argb)                          -- couleur 5-5-4 bits en deux octets
    local c = entier(argb)
    local v = ((c >> 16) & 255) >> 3 << 9 | ((c >> 8) & 255) >> 3 << 4 | (c & 255) >> 4
    return string.char(v >> 7, v & 127)
end
local function pose(cle, octets)                   -- trame a tenir a jour sur la carte
    if not connu[cle] then connu[cle] = true; ordre[#ordre + 1] = cle end
    want[cle] = octets
end

------------------------------------------- CLIPS ---------------------------------------------
local function largeur() return page == 3 and voies or page == 1 and cv or COLS end
local function nbCases() return cv // COLS * COLS * ROWS end
local function ou(i)                               -- case i -> colonne, rangee (48..95 : moitie droite)
    local m = i // (COLS * ROWS); i = i % (COLS * ROWS)
    return m * COLS + i % COLS, i // COLS
end
local function place()
    local a = ap()
    pcall(a.SetFollowsTUI, false)
    pcall(a.SetColumns, cv); pcall(a.SetRows, ROWS)
    if not pcall(a.MoveTo, col0, row0 + ROW_BASE) then
        pcall(a.MoveToColumn, col0); pcall(a.MoveToRow, row0 + ROW_BASE)
    end
end
local function readCell(i, n)
    local c, r = ou(i)
    if col0 + c >= n then cells[i] = string.char(i, 0, 0, 0); return end      -- pas de piste ici : ne rien demander
    local ok, st, coul = pcall(function()
        local cp = ap().clipProperties[c][r]
        local e = cp.State.value
        if entier(e) > 1 then                      -- la selection n'interesse que les vrais clips
            local s = lire(function() return cp.Selected.value end, false)
            if s == true or s == 1 then clipChoisi = i elseif clipChoisi == i then clipChoisi = nil end
        elseif clipChoisi == i then clipChoisi = nil end
        return e, cp.Colour.value
    end)
    if not ok then
        if c >= COLS then                          -- la MPC refuse une grille de 16 : on revient a 8, sans insister
            rates = rates + 1
            if rates >= 60 then cv, rates, placer, lireClip = COLS, 0, true, 0; say("S25", "grille de 16 impossible"); journal("grille 16 refusee", tostring(st)) end
        end
        return
    end
    if c >= COLS then rates = 0 end
    st = borne(entier(st), 0, 15)
    cells[i] = string.char(i, st) .. (st > 1 and col2(coul) or "\0\0")
end
-------------------------------------- LECTURE DES PAGES --------------------------------------
-- Uniquement des proprietes (.value) : elles ne coutent presque rien a la MPC.
local function lireEntete()
    local i = currentIndex()
    local sel = (i >= col0 and i < col0 + largeur()) and i - col0 or 127
    pose("tete", string.char(2, col0 // COLS, borne(row0, 0, 127), sel, cv, 37, clipChoisi and clipChoisi + 1 or 0, borne(col0, 0, 127)))
end
local function lireNoms(de)
    local n = trackCount()
    for c = de or 0, (de or 0) + COLS - 1 do
        local s = ""
        if col0 + c < n then s = clean(lire(function() return mpc.tracks.normalTracks[col0 + c].Name.value end, ""), 8) end
        pose("nom" .. c, string.char(3, c) .. s)
    end
end
local function lireCouleurs(de)                    -- couleur des pistes, pour la page CLIPS
    local n, s = trackCount(), string.char(10, de)
    for c = de, de + COLS - 1 do
        s = s .. (col0 + c < n and col2(lire(function() return mpc.tracks.normalTracks[col0 + c].Colour.value end, 0)) or "\0\0")
    end
    pose("coul" .. de, s)
end
local function lirePiste()
    local t = mpc.tracks.currentTrack
    pose("piste", string.char(8) .. col2(lire(function() return t.Colour.value end, 0)) .. clean(lire(function() return t.Name.value end, ""), 20))
end
local function lireQLinks()
    local q = mpc.controlSurface.qlinks
    qMoitie = 8 - qMoitie
    for i = qMoitie, qMoitie + 7 do
        local nom = clean(lire(function() return q[i].TargetName.value end, ""), 18)
        local val = clean(lire(function() return q[i].ValueString.value end, ""), 12)
        pose("qn" .. i, string.char(4, i) .. nom)
        local cle = nom .. "\1" .. val
        if qPos[i] == nil or qPos[i].cle ~= cle then            -- valeur changee : relire la position
            qPos[i] = { cle = cle, pos = qPos[i] and qPos[i].pos or 0 }; qRelire[i] = 2
        end
        pose("qv" .. i, string.char(5, i, qPos[i].pos) .. val)
    end
end
local PARAMS = { [0] = "Volume", "Pan", "Send1", "Send2", "Send3", "Send4" }
local function lireMixeur(de)
    local n = trackCount()
    for c = de, de + 3 do
        local s = string.char(6, c, 0, 0, 0, 0, 0, 0, 0)
        if col0 + c < n then
            local t = mpc.tracks.normalTracks[col0 + c]
            local fl = 8 + (lire(function() return t.Mute.value end) and 1 or 0) + (lire(function() return t.Solo.value end) and 2 or 0)
                + (lire(function() return t.RecArm.value end) and 4 or 0)
            local v = borne(entier((tonumber(lire(function() return t[PARAMS[param]].value end, 0)) or 0) * 16383 + 0.5), 0, 16383)
            local db = borne(entier((tonumber(lire(function() return t.VolumeDB.value end, -100)) or -100) * 10 + 0.5) + 1000, 0, 2000)
            s = string.char(6, c, fl) .. col2(lire(function() return t.Colour.value end, 0)) .. string.char(v >> 7, v & 127, db >> 7, db & 127)
        end
        pose("mix" .. c, s)
    end
end
local function modeActuel() return lire(function() return mpc.engineMode.CurrentMode.value end, "") end
local function lireEtat()
    local q = mpc.sequencer
    local function b(k) return lire(function() return q[k].value end) and 1 or 0 end
    local bpm = borne(entier((tonumber(lire(function() return mpc.project.BPM.value end, 0)) or 0) * 10 + 0.5), 0, 9999)
    pose("etat", string.char(7, b("Playing"), borne(entier(lire(function() return q.RecordState.value end, 0)), 0, 2),
        borne(entier(lire(function() return q.OverdubState.value end, 0)), 0, 2), b("MetronomeEnabled"), b("Loop"),
        bpm >> 7, bpm & 127, VUE_DE[modeActuel()] or 127, mixK))
end
local function lirePreset()
    pose("preset", string.char(9) .. clean(lire(function() return mpc.tracks.currentTrack.PluginPresetName.value end, ""), 26))
end

local function lirePage()
    if page == 1 then lireEntete(); moitie = cv > COLS and COLS - moitie // COLS * COLS or 0; lireNoms(moitie); lireCouleurs(moitie)
    elseif page == 2 then lireQLinks(); lirePiste(); lireEtat()            -- etat : boutons autour de l'ecran de la MPC
    elseif page == 3 then                                     -- 4 pistes par passage
        moitie = (moitie + 4) % voies
        lireEntete(); if moitie % 8 == 0 then lireNoms(moitie) end; lireMixeur(moitie)
    elseif page == 4 then lireEtat()
    elseif page == 5 then lireEtat(); lirePiste(); if LIRE_PRESET then lirePreset() end end
end

-------------------------------------------- ENVOI --------------------------------------------
local function trame(octets)
    if sysOK then s25mpc.midiOut.SendMIDISysex("\125\78" .. octets, OUT); return end
    for k = 1, #octets do ccFile[#ccFile + 1] = { k - 1, octets:byte(k) } end
    ccFile[#ccFile + 1] = { 126, #octets }
end
local vieA
local function jeSuisLa()                                       -- signe de vie direct, sans passer par la file d'attente
    vieA = now()
    if sysOK then s25mpc.midiOut.SendMIDISysex("\125\78\0\1", OUT); return end
    if depuis(helloAt) < 500 or #ccFile > 0 then return end      -- mode CC : ne pas couper une trame en cours
    for k, v in ipairs({ 0, 1 }) do s25mpc.midiOut.SendMIDICC(CH_OUT, k - 1, v, OUT) end
    s25mpc.midiOut.SendMIDICC(CH_OUT, 126, 2, OUT)
end
local function envoyer()
    if not sysOK and depuis(helloAt) < 500 then return end      -- on attend la reponse au SysEx
    if #ccFile > 0 then                                         -- secours : 5 CC par passage
        for _ = 1, math.min(5, #ccFile) do local m = table.remove(ccFile, 1); s25mpc.midiOut.SendMIDICC(CH_OUT, m[1], m[2], OUT) end
        if #ccFile >= 5 then return end                         -- sinon on prepare deja la suite
    end
    if page == 1 then
        local t = {}
        if want.tete and want.tete ~= sent.tete then sent.tete = want.tete; trame(want.tete); return end   -- d'abord ou l'on est
        for i = 0, nbCases() - 1 do
            if cells[i] and cells[i] ~= cellSent[i] then
                t[#t + 1] = cells[i]; cellSent[i] = cells[i]
                if #t >= (sysOK and 24 or 6) then break end
            end
        end
        if #t > 0 then trame("\1" .. table.concat(t)); return end
    end
    for _ = 1, #ordre do                                        -- une trame par passage, chacune son tour
        curseur = curseur % #ordre + 1
        local k = ordre[curseur]
        if want[k] and want[k] ~= sent[k] then sent[k] = want[k]; trame(want[k]); return end
    end
end

------------------------------------------- ACTIONS -------------------------------------------
local function appui(nom)
    local b = mpc.controlSurface[nom]
    if b == nil then error("bouton " .. nom .. " absent") end
    b.Press()
end
-- Mixeur pistes : chaque appui passe a la page suivante (touches F de la MPC : 1 volume, 2 pan/volume, 3 send, 4 effets, 5 entree/sortie)
local MIX_VUE, MIX_TOUCHES = 7, { 2, 5, 3, 4 }              -- pan/volume, entree/sortie, send, effets
local function vue(i)
    local v = VUES[i]
    if not v then return end
    if i == MIX_VUE then
        local dedans = modeActuel() == v[1]
        local suite = dedans or mixA
        local n = math.max(mixAppuis, 1); mixAppuis = 0
        mixK = ((suite and mixK or 0) + n - 1) % #MIX_TOUCHES + 1
        mixA = { fin = now() + 2500, pret = dedans and now() or nil }
        if suite then return end
    else mixK, mixA, mixAppuis = 0, nil, 0 end
    mpc.engineMode.RequestModeChange(v[1])
    vueAttend = v[2] and { v = v, avant = modeActuel(), a = now() + 350 } or nil
end
local function suivreVue()                                      -- la vue n'a pas change : bouton de secours
    if not vueAttend or pasEncore(vueAttend.a) then return end
    local w = vueAttend; vueAttend = nil
    if modeActuel() ~= w.v[1] and modeActuel() == w.avant then appui(w.v[2]) end
end
local function suivreMixeur()                                   -- n'appuie sur F que si le mixeur est vraiment affiche
    if not mixA then return end
    local t = now()
    if not pasEncore(mixA.fin) then mixA = nil; return end
    if modeActuel() ~= VUES[MIX_VUE][1] then mixA.pret = nil; return end
    if not mixA.pret then mixA.pret = t + 400; return end
    if pasEncore(mixA.pret) then return end
    mixA = nil
    etape("touche F", MIX_TOUCHES[mixK])
    local b = mpc.controlSurface["fKey" .. MIX_TOUCHES[mixK]]
    b.Press(); b.Release()
end
-- Ecran de la MPC sur le controleur : pistes, haut/bas et molette Data, un pas a la fois
local eP, eV, eD, eAppui, eA = 0, 0, 0, 0, nil
local function touche(nom)
    local b = mpc.controlSurface[nom]
    if b then b.Press(); pcall(b.Release) end
end
local function encodeursEcran(ouverte)
    if eD ~= 0 then
        local d = borne(eD, -8, 8); eD = eD - d
        mpc.controlSurface.dataDial.Twist(d); return
    end
    if eAppui > 0 then eAppui = eAppui - 1; mpc.controlSurface.dataDial.Press(); return end
    if eP == 0 and eV == 0 or eA and pasEncore(eA) then return end
    eA = now() + 50
    if eV ~= 0 then
        local d = eV > 0 and 1 or -1; eV = eV - d
        touche(d > 0 and "cursorDown" or "cursorUp"); return
    end
    local d = eP > 0 and 1 or -1; eP = eP - d
    if ouverte then return end
    if modeActuel() == "Clip Matrix" then touche(d > 0 and "cursorRight" or "cursorLeft")
    elseif d > 0 then mpc.tracks.currentTrack.Next() else mpc.tracks.currentTrack.Previous() end
end
local function piste(c)
    local i = col0 + c
    if i < trackCount() then return mpc.tracks.normalTracks[i], i end
end
-- Bouton Q-Link : un appui court ne change que la colonne ; tenu, il ouvre la fenetre des modes.
-- Premier toucher : tenu. Deuxieme toucher, ou 15 s plus tard : relache.
local qTenu
local function lacherQLink()
    if not qTenu then return end
    qTenu = nil; etape("Q-Link relache")
    local ok, err = pcall(function() mpc.controlSurface.qlink.Release() end)
    if not ok then journal("Q-Link Release", err) end
end
local function tenirQLink()
    if qTenu then lacherQLink(); return end
    local b = mpc.controlSurface.qlink
    if b == nil then error("bouton qlink absent") end
    qTenu = now() + 15000; etape("Q-Link tenu")
    b.Hold()
end
local COMMANDES = {
    [1] = function() mpc.sequencer.TogglePlay() end,
    [2] = function() mpc.sequencer.PlayStart() end,
    [3] = function() mpc.sequencer.Stop() end,
    [4] = function() if mpc.sequencer.RecordState.value == 0 then mpc.sequencer.Record() else mpc.sequencer.RecordOff() end end,
    [5] = function() if mpc.sequencer.OverdubState.value == 0 then mpc.sequencer.Overdub() else mpc.sequencer.RecordOff() end end,
    [6] = function() mpc.sequencer.MetronomeEnabled.value = not mpc.sequencer.MetronomeEnabled.value end,
    [7] = function() mpc.sequencer.Loop.value = not mpc.sequencer.Loop.value end,
    [8] = function() appui("tapTempo") end,
    [9] = function() mpc.commandManager.Undo() end,
    [10] = function() mpc.commandManager.Redo() end,
    [11] = tenirQLink,
}
local function toucherClip(i)
        local c, r = ou(i)
        local st = entier(lire(function() return ap().clipProperties[c][r].State.value end, 0))
        if st == 4 or st == 3 then ap().StopClipsOnTrack(c) elseif st >= 2 then ap().TriggerClip(c, r) end
        toRead[i] = 1
end
local function creerClip(i)                         -- case vide : clip neuf, longueur par defaut de la MPC
    local c, r = ou(i)
    local col, row = col0 + c, row0 + ROW_BASE + r
    if col >= trackCount() then return end
    local st = entier(lire(function() return ap().clipProperties[c][r].State.value end, 0))
    if st ~= 1 then return end                      -- jamais par-dessus un clip
    if lire(function() return mpc.clipMatrix.HasClip(col, row) end, false) then return end
    etape("nouveau clip, piste", col + 1, "scene", row)
    mpc.clipMatrix.CreateClip(col, row)
    toRead[i] = 1
end
local function etatClip(c, r) return entier(lire(function() return ap().clipProperties[c][r].State.value end, 0)) end
local function choisi(c, r) local s = lire(function() return ap().clipProperties[c][r].Selected.value end, false); return s == true or s == 1 end
local function oterClip(i)                         -- doigt garde 3 s : supprime le clip
    local c, r = ou(i)
    local col, row = col0 + c, row0 + ROW_BASE + r
    if col >= trackCount() then return end
    local st = etatClip(c, r)
    if st < 2 or st > 5 then return end             -- vide, ou en enregistrement : ne rien toucher
    etape("supprime clip, piste", col + 1, "scene", row, "etat", st, "present", tostring(lire(function() return mpc.clipMatrix.HasClip(col, row) end, "?")))
    verif = { quoi = 2, i = i, c = c, r = r, col = col, row = row, a = now() }
    mpc.clipMatrix.DeleteClip(col, row)
    if clipChoisi == i then clipChoisi = nil end
    toRead[i] = 1
end
local function choisirClip(i)                       -- doigt garde 2 s : selectionne sans lancer ni arreter
    local c, r = ou(i)
    if etatClip(c, r) < 2 then return end
    etape("selectionne clip, piste", col0 + c + 1, "scene", row0 + ROW_BASE + r)
    verif = { quoi = 1, i = i, c = c, r = r, col = col0 + c, row = row0 + ROW_BASE + r, a = now() }
    ap().SelectClip(c, r)
    toRead[i] = 1; if clipChoisi then toRead[clipChoisi] = 1 end
end
local function verifier()                           -- 0,4 s apres : sinon essayer l'autre fonction une fois, puis le dire
    local v = verif; if not v or depuis(v.a) < 400 then return end
    verif = nil
    if page ~= 1 or placer or col0 + v.c ~= v.col or row0 + ROW_BASE + v.r ~= v.row then return end
    toRead[v.i] = 1
    if v.quoi == 1 then
        if choisi(v.c, v.r) then return end
        if not v.bis then v.bis, v.a, verif = true, now(), v; etape("selection : autre essai"); mpc.clipMatrix.SelectClip(v.col, v.row); return end
        say("S25", "selection refusee par la MPC"); journal("selection refusee", v.col, v.row)
    else
        local st = etatClip(v.c, v.r)
        if st < 2 then return end
        say("S25", "suppression refusee par la MPC"); journal("suppression refusee", v.col, v.row, "etat", st)
    end
end
local function action(cc, v)
    if cc < COLS * ROWS then toucherClip(cc)
    elseif cc == 54 then if v < nbCases() then toucherClip(v) end
    elseif cc == 56 then if page == 1 and v < nbCases() then clipNeuf = v end
    elseif cc == 57 then if page == 1 and v < nbCases() then choisirClip(v) end
    elseif cc == 58 then if page == 1 and v < nbCases() then clipOte = v end
    elseif cc < COLS * ROWS + ROWS then ap().TriggerRow(cc - COLS * ROWS)
    elseif cc == 60 or cc == 61 then
        local pas = v == 1 and 1 or largeur()                -- 1 : une piste ; sinon une page entiere
        if cc == 61 and pas == 1 and col0 + largeur() >= trackCount() then return end      -- derniere piste deja visible
        local n = col0 + (cc == 60 and -pas or pas)
        if n < 0 and col0 > 0 then n = 0 end
        if n >= 0 and n < math.max(trackCount(), 1) then col0 = n; placer = true end
    elseif cc == 62 or cc == 63 then
        local pas = v == 1 and 1 or ROWS
        local n = row0 + (cc == 62 and -pas or pas)
        if n < 0 and row0 > 0 then n = 0 end
        local ok, rows = pcall(mpc.clipMatrix.GetRows)
        if n >= 0 and n < 120 and (not ok or type(rows) ~= "number" or n < rows) then row0 = n; placer = true end
    elseif cc == 66 then mpc.clipMatrix.StopAllClips()
    elseif cc == 70 then vueVoulue = v; if v == MIX_VUE then mixAppuis = mixAppuis + 1 end
    elseif cc == 71 then if COMMANDES[v] then COMMANDES[v]() end
    elseif cc == 77 then eP = borne(eP + (v < 64 and v or v - 128), -8, 8)
    elseif cc == 79 then eV = borne(eV + (v < 64 and v or v - 128), -8, 8)
    elseif cc == 110 then eD = borne(eD + (v < 64 and v or v - 128), -32, 32)
    elseif cc == 111 then eAppui = math.min(eAppui + 1, 2)
    elseif cc == 72 then param = borne(v, 0, 5)
    elseif cc == 73 then local t, i = piste(v); if t then mpc.clipMatrix.SelectTrack(i) end
    elseif cc == 74 then local t = piste(v); if t then t.Mute.value = not t.Mute.value end
    elseif cc == 75 then local t = piste(v); 
        if t then
            local n = not t.Solo.value
            if not pcall(function() t.Solo.value = n end) then mpc.tracks.SetSolo(t.Name.value, n) end
        end
    elseif cc == 76 then
        local t = piste(v)
        if t then local n = not t.RecArm.value; if not pcall(t.SetRecArm, n) then t.RecArm.value = n end end
    elseif cc >= 112 then fin[cc - 112] = v
    elseif cc >= 80 and cc < 88 then
        local t = piste(cc - 80)
        if t then t[PARAMS[param]].value = borne((v << 7 | (fin[cc - 80] or 0)) / 16383, 0.0, 1.0) end
    elseif page == 3 and cc >= 98 and cc < 106 then fin[cc - 90] = v
    elseif page == 3 and cc >= 90 and cc < 98 then
        local t = piste(cc - 82)
        if t then t[PARAMS[param]].value = borne((v << 7 | (fin[cc - 82] or 0)) / 16383, 0.0, 1.0) end
    elseif cc >= 90 and cc < 106 then                           -- regroupe, applique au passage suivant
        local d = v < 64 and v or v - 128
        qTour[cc - 90] = (qTour[cc - 90] or 0) + d
    elseif cc == 106 then local q = mpc.controlSurface.qlinks[v]; if q then q.Touch() end
    elseif cc == 107 then if v == 1 then mpc.tracks.currentTrack.Previous() else mpc.tracks.currentTrack.Next() end
    elseif cc == 108 then if v == 1 then mpc.tracks.currentTrack.PrevPluginPreset() else mpc.tracks.currentTrack.NextPluginPreset() end
    elseif cc == 109 then
        local b = tonumber(mpc.project.BPM.value) or 120
        mpc.project.BPM.value = borne(math.floor(b + 0.5) + (v < 64 and v or v - 128), 30, 300)
    end
end
local function tournerQLinks()                                  -- appels couteux : 2 au maximum par passage
    local n = 0
    for i = 0, 15 do
        local d = qTour[i]
        if d and d ~= 0 then
            local q = mpc.controlSurface.qlinks[i]
            local p = borne(d, -20, 20); qTour[i] = d - p
            if not pcall(q.Twist, p, false) then q.Twist(p) end
            qRelire[i] = 2; n = n + 1
            if n >= 2 then return end
        end
    end
    if n > 0 then return end
    for i = 0, 15 do                                            -- GetPosition a un temps de retard : relu 2 fois
        if qRelire[i] and qRelire[i] > 0 then
            qRelire[i] = qRelire[i] - 1
            local p = lire(function() return mpc.controlSurface.qlinks[i].GetPosition() end)
            if p and qPos[i] then qPos[i].pos = borne(entier(p), 0, 127) end
            return
        end
    end
end

----------------------------------- FONCTIONS APPELEES PAR LA MPC -----------------------------
local function fermer()
    lacherQLink()
    page = 0; ccFile = {}; eP, eV, eD, eAppui = 0, 0, 0, 0
end
local salue, recu = false, false
local function ouvrir(p, tout)
    if p < 1 or p > 5 then return end
    if not salue then
        salue = true; say("S25 3.7", "ecran connecte")
        journal("page ouverte", p, "pistes", trackCount(), "count", lire(function() return mpc.tracks.normalTracks.Count.value end, "nil"))
    end
    local perdu = page == p
    if page ~= p then
        etape("onglet", p)
        page = p
        ordre, connu, want, curseur = {}, {}, {}, 0
    end
    if tout then
        if perdu then etape("l'ecran ne recevait plus rien, reprise onglet", p, "SysEx", tostring(sysOK)) end
        sent, cellSent, ccFile, helloAt = {}, {}, {}, now()
            local ok, e = pcall(s25mpc.midiOut.SendMIDISysex, "\125\78\0\0", OUT)   -- question : SysEx recu ?
        if not ok then journal("SysEx refuse", tostring(e)) end
    end
end

local function passage()
    local f = fenetre()
    if f == 2 then rouvre = now() + 3000; vueAttend, vueVoulue, mixA, clipNeuf, clipOte, clipChoisi, verif, qTour = nil, nil, nil, nil, nil, nil, nil, {}; eP, eV, eD, eAppui = 0, 0, 0, 0; envoyer(); return end    -- projet : on attend, puis 3 s de plus
    if rouvre then if pasEncore(rouvre) then envoyer(); return end; rouvre = nil; compte = true end
    if f == 1 then                                                           -- fenetre simple : seulement les Q-Link
        vueAttend, vueVoulue, clipNeuf, clipOte = nil, nil, nil, nil
        if page == 2 then
            encodeursEcran(true)
            if tick % 2 == 0 then tournerQLinks() end
            if tick % 3 == 0 then lireQLinks() end
        end
        envoyer()
        return
    end
    if trackCount() == 0 and depuis(chargeA) < 20000 then return end        -- projet pas encore ouvert
    if compte then compte = false; if col0 > 0 and col0 >= trackCount() then col0 = 0 end; placer = true end
    if verif then local ok, e = pcall(verifier); if not ok then verif = nil; report("verifier clip", e) end end
    if clipOte then
        local i = clipOte; clipOte = nil
        if page == 1 and not placer then local ok, e = pcall(oterClip, i); if not ok then report("supprimer clip", e) end end
    end
    if clipNeuf then                                                          -- cree ici, au passage suivant, pas pendant la reception
        local i = clipNeuf; clipNeuf = nil
        if page == 1 and not placer then local ok, e = pcall(creerClip, i); if not ok then report("nouveau clip", e) end end
    end
    if placer then clipChoisi = nil end
    if page == 1 and placer then etape("place la grille"); placer = false; place() end
    if vueVoulue and (not vueA or depuis(vueA) >= 350) then      -- une vue a la fois, seulement la derniere demandee
        local v = vueVoulue; vueVoulue, vueA = nil, now(); etape("vue", v); vue(v)
    end
    suivreVue(); suivreMixeur(); encodeursEcran(false)
    if page == 1 then
        local nb = trackCount()
        for i = 0, nbCases() - 1 do                              -- d'abord la case touchee, puis 6 ou 9 cases chacune leur tour
            if toRead[i] == 1 then toRead[i] = nil; readCell(i, nb) end
        end
        for _ = 1, cv > COLS and 9 or 6 do readCell(lireClip, nb); lireClip = (lireClip + 1) % nbCases() end
    end
    if page ~= 3 and tick % 2 == 0 then tournerQLinks() end                 -- encodeurs : actifs aussi sur CLIPS, VUES, LECTURE
    if tick % 3 == 0 then lirePage() end
    envoyer()
end
function s25mpc.HandleTimer()
    if page == 0 then
        return
    end
    if depuis(lastSeen) > ALIVE_MS then fermer(); return end
    if qTenu and not pasEncore(qTenu) then lacherQLink() end
    if not vieA or depuis(vieA) >= 1500 then pcall(jeSuisLa) end          -- meme pendant un chargement ou une fenetre ouverte
    if pasEncore(settleAt) then pcall(envoyer); return end
    tick = tick + 1
    local ok, err = pcall(passage)
    if not ok then report("affichage", err) end
end

function s25mpc.HandleMIDICC(channel, cc, value)
    if not recu then recu = true; journal("premier CC recu : canal", channel, "cc", cc, "valeur", value) end
    if channel ~= CH then return end
    lastSeen = now()
    if cc == 64 then ouvrir(value, true); return
    elseif cc == 68 then
        if page ~= value then ouvrir(value, true)
        else pcall(jeSuisLa) end
        return
    elseif cc == 65 then fermer(); return
    elseif cc == 78 then
        local n = value == 16 and 16 or 8
        if n ~= voies then voies, moitie = n, 0; for c = 8, 15 do want["nom" .. c], want["mix" .. c], sent["nom" .. c], sent["mix" .. c] = nil end end
        return
    elseif cc == 55 then                                         -- grille de clips : 8 ou 16 pistes
        local n = value == 16 and 16 or 8
        if n ~= cv then
            cv, rates, lireClip, placer = n, 0, 0, true
            for i = COLS * ROWS, 2 * COLS * ROWS - 1 do cells[i], cellSent[i], toRead[i] = nil, nil, nil end
            if page == 1 then for c = 8, 15 do want["nom" .. c], sent["nom" .. c] = nil end; want.coul8, sent.coul8 = nil end
        end
        return
    elseif cc == 67 then
        if not sysOK then sysOK = true; journal("SysEx accepte"); sent, cellSent, ccFile = {}, {}, {} end
        return
    end
    if page == 0 or pasEncore(settleAt) or (rouvre and pasEncore(rouvre)) then return end
    local f = fenetre()                                          -- fenetre ouverte : Q-Link et transport seulement
    if f == 2 then trace("fenetre", popup, "ignore : cc", cc); return end
    if f == 1 and not (cc >= 90 and cc <= 106 and page == 2 or (cc == 77 or cc == 79 or cc == 110 or cc == 111) and page == 2 or cc == 71 and (value <= 8 or value == 11)) then trace("fenetre", popup, "ignore : cc", cc); return end
    if cc < 72 or cc >= 73 and cc <= 76 or cc >= 107 and cc <= 109 then trace("page", page, "cc", cc, "valeur", value)
    elseif cc < 112 and cc >= 80 and not traceA or traceA and depuis(traceA) > 2000 then trace("page", page, "tourne cc", cc) end
    local ok, err = pcall(action, cc, value)
    if not ok then report("commande " .. cc, err) end
end

function s25mpc.HandleMIDINoteOn(channel, note, velocity) end
function s25mpc.HandleMIDINoteOff(channel, note, velocity) end
function s25mpc.HandleMIDISysex(chars) end

local function onCount()
    settleAt = now() + SETTLE_MS                    -- projet en chargement : on ne lit rien
    compte = true
end

function s25mpc.OnLoad()
    page, sysOK, errs, lastSeen, chargeA, nbA = 0, false, 0, now(), now(), nil
    settleAt = now() + SETTLE_MS
    for c = 0, LAST_CC do s25mpc.mappings.script.AddCCToScript(CH, c) end
    pcall(function() mpc.tracks.normalTracks.Count:listen(onCount, NAME) end)
    s25mpc.timer.Start(TICK_MS)
    say("S25 3.7", "script actif"); journal("3.7 charge")
end
function s25mpc.OnUnload()
    journal("arret")
    s25mpc.timer.Stop()
    fermer()
    pcall(function() mpc.tracks.normalTracks.Count:stopListening(NAME) end)
    for c = 0, LAST_CC do pcall(s25mpc.mappings.script.RemoveCCToScript, CH, c) end
end
function s25mpc.ResetControls() sent, cellSent = {}, {} end
FIN_LUA
cat > ini.neuf <<'FIN_INI'
[info]
; Script MPC pour l'application Android MPC Controleur
device=@NOM@
manufacturer=DIY
input=@NOM@,@NOM@ Bluetooth
output=@NOM@,@NOM@ Bluetooth
script=s25mpc.lua
scriptVersion=1.0
FIN_INI
[ "$(md5sum < lua.neuf | cut -c1-32)" = 50c064a9dcdb20983b2aee4c645f0c5f ] && [ "$(md5sum < ini.neuf | cut -c1-32)" = 876b626b0e77c1b9d7400faf526dcbd0 ] || { echo "Copie abimee : rien n'est installe."; exit 1; }
N="$NOM" awk '{ r = ""; while ((i = index($0, "@NOM@"))) { r = r substr($0, 1, i-1) ENVIRON["N"]; $0 = substr($0, i+5) } print r $0 }' ini.neuf > ini.pret && [ -s ini.pret ] || { echo "Nom impossible a ecrire : rien n'est installe."; exit 1; }
rm -f ini.neuf; mv lua.neuf s25mpc.lua && mv ini.pret s25mpc.ini && sync || exit 1
echo "OK : script 3.7 du telephone installe."
