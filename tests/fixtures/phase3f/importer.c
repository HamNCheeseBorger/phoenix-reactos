__declspec(dllimport) int Magic(void);
__declspec(dllexport) int Entry(void) { return Magic(); }
