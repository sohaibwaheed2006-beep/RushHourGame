// ===========================================================================
//  Rush Hour - City Taxi : starts the game in the browser
//
//  js-dos (DOSBox compiled to WebAssembly) runs the real DOS program
//  RUSHHOUR.EXE. We give DOSBox two files and a start-up script:
//    RUSHHOUR.EXE  the game, built from src/ by tools/build_web.py
//    PLAY.BAT      runs the game again after [6] Exit, so the player
//                  never ends up at a bare DOS prompt
// ===========================================================================

const JSDOS = "https://cdn.jsdelivr.net/npm/js-dos@8.5.3/dist/";

// DOS batch files need CR+LF line endings
const PLAY_BAT = [
  "@echo off",
  ":loop",
  "cls",
  "RUSHHOUR.EXE",
  "cls",
  "echo.",
  "echo   Thanks for playing RUSH HOUR - CITY TAXI!",
  "echo.",
  "echo   Press any key to drive again...",
  "pause > nul",
  "goto loop",
  ""
].join("\r\n");

// DOSBox settings: mount this folder as C: and start PLAY.BAT
const DOSBOX_CONF = [
  "[sdl]",
  "autolock=false",
  "[cpu]",
  "core=auto",
  "cycles=auto",
  "[autoexec]",
  "mount c .",
  "c:",
  "PLAY.BAT",
  ""
].join("\n");

async function startGame() {
  const exe = new Uint8Array(await (await fetch("RUSHHOUR.EXE")).arrayBuffer());
  Dos(document.getElementById("dos"), {
    pathPrefix: JSDOS + "emulators/",
    dosboxConf: DOSBOX_CONF,
    initFs: [
      { path: "RUSHHOUR.EXE", contents: exe },
      { path: "PLAY.BAT", contents: new TextEncoder().encode(PLAY_BAT) }
    ],
    autoStart: true,
    theme: "dark",
    renderAspect: "Fit",
    imageRendering: "smooth"
  });
}

startGame();
