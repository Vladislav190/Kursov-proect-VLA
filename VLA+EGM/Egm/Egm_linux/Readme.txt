1).
	1. Download MingW from winlibs.org
	2. Add bin folder of downloaded binaries to the Enviroment Variables 
 	3. Download Cmake binaries, add bin folder in Enviroment Variables

2). Создать папку build и из неё запустить
cmake -G "MinGW Makefiles" ..
MinGW32-make или cmake --build .