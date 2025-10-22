# Half-Life SDK - WASM Edition

This repository is a fork of FWGS/hlsdk-portable which compiles the end result to cross-platform webassembly modules instead of DLLs.

Also included is `testWasmLoad.js`, a nodejs script which loads the server dll and tests certain aspects of the API.

This also demonstrates:

* Adjusting the Engine and Entity APIs to work with the webassembly import and export interfaces.
* Enumerating think functions from the built object files for the save/load system (i.e. `genExportList.py`).
* Avoiding hard dependencies on wasi functions (so it's easy to load anywhere!).
* Handling cvar, string, globals and entity data between the host and wasm module.

Unfortunately there is no code present to interop the built module with goldsrc or xash3d - this is left as a possible exercise for any another interested party.

In addition while currently the client module can be built, no specific adaptations have been made to get it to work.

## Building

To build on linux, first install the emscripten sdk then try the folllowing:

   mkdir buildwasm
   cd buildwasm
   emcmake cmake -G "Unix Makefiles" ..
   make

You should then end up with `./cl_dll/client_emscripten_wasm32.wasm`, `./dlls/server.wasm`

To test load `server.wasm` run:

   cd buildwasm
   node ../testWasmLoad.js


