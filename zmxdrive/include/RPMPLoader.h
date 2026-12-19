using namespace std;
#if !defined(RASPPI) 
#if defined(WIN32)
#include "direntwin.h"
#else
#include "dirent.h"
#endif
// #include <unistd.h>
#include <sys/stat.h>
#include <locale>
#else
#if !defined(VFS)
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#endif


extern "C" {
void __sync_synchronize() {};
#include "sha1.h"
}
using namespace std;
#endif
#define MAX_ROMSIZE (4*1024*1024)
#if defined(RASPPI)
//#define printf(fmt, ...) (0)
// #define printf addstrf
#endif
typedef unsigned char byte;

//#define LZMA_SUPPORT
#if defined(LZMA_SUPPORT)
#include "minlzma.h"
#endif
#define LHA_SUPPORT
#if defined(LHA_SUPPORT)
extern "C" {
	#include "lha_reader.h"	
	int unpackable;
	// unsigned char *COMPRESSED;
	// ulong compsize, origsize;
	// unsigned char GETC() {
	// 	// printf("%02x", *COMPRESSED);
	// 	return *COMPRESSED++;
	// }
}
#endif
#define ZIP_SUPPORT
#if defined(ZIP_SUPPORT)
#include "miniz.h"
#define MINIZ_NO_TIME
#define MINIZ_NO_STDIO
#define MINIZ_NO_MALLOC
// // bring in the prototypes for lzh.c
// unsigned int DecodedLength(unsigned char *in);
// unsigned int Decode(unsigned char *in, unsigned char *out);
// unsigned int Encode(unsigned char *in, unsigned int inlen, unsigned char *out);
#endif

#include <vector>
#include <map>
#include <algorithm>

#if defined(RASPPI) && !defined(VFS)
#define FATFS_WRAPPER_REPLACE_STDIO
#include "fatfs_wrapper.h"
#endif

bool extram;

class ROMDATA {
public:
	char filename[2048];
	char type;
	int size;
	char string[1024];
	ROMDATA(char *name, char type, int size) 
	{
		strcpy(filename,name);
		this->type = type;
		this->size = size;
	}
	char *c_str()
	{
		sprintf(string, "%s(%c,%d)", filename, type, size);
		return string;
	}
};

template<typename charT>
struct my_equal {
    my_equal( const std::locale& loc ) : loc_(loc) {}
    bool operator()(charT ch1, charT ch2) {
        return std::toupper(ch1, loc_) == std::toupper(ch2, loc_);
    }
private:
    const std::locale& loc_;
};

template<typename T>
int ci_find_substr( const T& str1, const T& str2, const std::locale& loc = std::locale() )
{
    typename T::const_iterator it = std::search( str1.begin(), str1.end(), 
        str2.begin(), str2.end(), my_equal<typename T::value_type>(loc) );
    if ( it != str1.end() ) return it - str1.begin();
    else return -1; // not found
}

#include <vector>
class CRPMPLoader {
private:
	int size;
	int romtype;
	char romfiles[0x40000];
	char romfiles2[0x40000];
	int romlen;
	int romnum;
	int cursor;
	char selectedfile[1024];
	char romname[2048];
	char basedir[2048];
	char title[2048];
	bool completed = false;
	bool flag = false;
	int total;
	int part_num;
	char curdir[2048];
	char cfgpath[2048];
	uint16_t exec_addr = 0;
	ROMDATA *multidisks;
	int disk_pos;
	int disk_len = 0;
	vector<ROMDATA> roms;
	vector<ROMDATA> part;
	vector<ROMDATA> compfiles;
	// unsigned char sha0[65536];
	map<string, vector<ROMDATA>> mm;
	unsigned char rom[MAX_ROMSIZE];
	unsigned char compressed[MAX_ROMSIZE];
	char path[2048];
	FILE *mv2;
	char MV2_DATA[0x4000];
	char s_mv2Buf[65536];
	DIR *bg_dir = nullptr;
	std::string bg_dir0;
	std::string bg_cdirstr;

	void close_bg_scan()
	{
		if (bg_dir)
		{
			closedir(bg_dir);
			bg_dir = nullptr;
		}
		bg_dir0.clear();
		bg_cdirstr.clear();
	}

	bool push_dirent(const struct dirent *entry)
	{
		const char *fname = entry->d_name;
		if (!fname || fname[0] == '.') return false;
		if (strcasestr(fname, ".rom") || strcasestr(fname, ".mx2")
			|| strcasestr(fname, ".mx1") || strcasestr(fname, ".dsk") || strcasestr(fname, ".zip"))
		{
			if (!strcasestr(fname, ".sram"))
			{
				roms.push_back(ROMDATA((char *)fname, 'F', -1));
				return true;
			}
			return false;
		}
		if (strcasestr(fname, ".lzh"))
		{
			roms.push_back(ROMDATA((char *)fname, 'Z', -1));
			return true;
		}
		if (strcasestr(fname, ".mv2"))
		{
			roms.push_back(ROMDATA((char *)fname, 'V', -1));
			return true;
		}
		if (entry->d_type == DT_DIR)
		{
			roms.push_back(ROMDATA((char *)fname, 'D', 0));
			return true;
		}
		if (entry->d_type == DT_UNKNOWN && !bg_dir0.empty())
		{
			char fullname[4096];
			struct stat st;
			snprintf(fullname, sizeof(fullname), "%s/%s", bg_dir0.c_str(), fname);
			if (stat(fullname, &st) == 0 && S_ISDIR(st.st_mode))
			{
				roms.push_back(ROMDATA((char *)fname, 'D', 0));
				return true;
			}
		}
		return false;
	}
public:
	unsigned readlen;
	int compfiles_no;
	bool launch;
//	char *files[10000];
	char cwd[256];
	char str[2048];
	CRPMPLoader()
	{
		memset(romfiles, 0, sizeof(romfiles));
		memset(selectedfile, 0, sizeof(selectedfile));
		readlen = MAX_ROMSIZE;
		cursor = 0;
		curdir[0] = 0;
		init();
	};
	CRPMPLoader(const char *dir)
	{
		strcpy(basedir, dir);
		printf("basedir:%s\n", basedir);
		readlen = MAX_ROMSIZE;
		cursor = 0;
		init();
	}
	void setBaseDir(const char *dir)
	{
		if (!dir) return;
		close_bg_scan();
		strncpy(basedir, dir, sizeof(basedir) - 1);
		basedir[sizeof(basedir) - 1] = 0;
		mm.clear();
		strcpy(curdir, "/");
		selectedfile[0] = 0;
		printf("basedir changed:%s\n", basedir);
	}
	static bool isDriveAccessible(const char *path)
	{
		struct dirent **list = NULL;
		int count = scandir(path, &list, NULL, NULL);
		if (count < 0 || !list) return false;
		bool has_entry = false;
		for (int i = 0; i < count; i++) {
			if (strcmp(list[i]->d_name, ".") != 0 && strcmp(list[i]->d_name, "..") != 0) {
				has_entry = true;
			}
			free(list[i]);
		}
		free(list);
		return has_entry;
	}
	ROMDATA *getdrivelist()
	{
		close_bg_scan();
		roms.clear();
		if (isDriveAccessible("/media/fat")) {
			roms.push_back(ROMDATA((char *)"/media/fat", 'M', 0));
		}
		for (int u = 0; u < 6; u++) {
			char usb[32];
			snprintf(usb, sizeof(usb), "/media/usb%d", u);
			if (isDriveAccessible(usb)) {
				roms.push_back(ROMDATA(usb, 'M', 0));
			}
		}
		romnum = total = roms.size();
		cursor = 0;
		printf("[ZMX] getdrivelist: found %d drives\n", romnum);
		return roms.data();
	}
	void init()
	{
		romnum = 0;
		cursor = 0;
		memset(selectedfile, 0, sizeof(selectedfile));
		memset(romname, 0, sizeof(romname));
		memset(title, 0, sizeof(title));
		completed = false;
		flag = false;
		total = 0;
		part_num = 0;
		memset(curdir, 0, sizeof(curdir));
		memset(cfgpath, 0, sizeof(cfgpath));
		exec_addr = 0;
		multidisks = NULL;
		disk_pos = 0;
		disk_len = 0;
		size = 0;
		compfiles_no = 0;
		launch = false;
		mv2 = NULL;
		readlen = MAX_ROMSIZE;
		memset(cwd, 0, sizeof(cwd));
		printf("sha0=%llx\n", (long long)sha0);
	}
	int getCursor()
	{
		return cursor;
	}
	int change_disk(int diskno)
	{
		int temp_pos = disk_pos;
		if (diskno<0)
		{
			if (diskno == -1)
			{
				temp_pos--;
				if (temp_pos < 0)
					temp_pos = disk_len-1;
			} else if (diskno == -2)
			{
				temp_pos++;
				if (temp_pos == disk_len)
					temp_pos = 0;
			}
		}
		else
		{
			if (!diskno  || (diskno > disk_len))
				return 0;
			else
				temp_pos = diskno - 1;
		}
		if (temp_pos == disk_pos)
			return -1;
		printf("disk_pos:%d. %s\n", (temp_pos+1), multidisks[temp_pos].filename);
		disk_pos = temp_pos;
		return disk_pos;
	}	
	unsigned char *load_disk(int disk_pos)
	{
		return fileRead(multidisks[disk_pos].filename);
	}
	char *getfiles()
	{
		return romfiles2;
	}
	void setSelectfile(char *str)
	{
		strcpy(selectedfile, str);
	}
	ROMDATA *romsearch(char *pattern)
	{
		part.clear();
		for(int i = 0; i < roms.size(); i++)
		{
			if (strcasestr(roms[i].filename, pattern))
			{
				part.push_back(roms[i]);
				// printf("%s(%d)\n", roms[i].filename, i);
			}
		}
		part_num = part.size();
		return part.data();
	}
	ROMDATA *multidisksearch(char *name)
	{
		disk_len = 0;
		part.clear();
		std::string str = name;
		int pos = ci_find_substr(str, std::string("disk "));
		std::string substr = str.substr(0,pos-5);
		printf("multidisksearch:%s\n", substr.c_str());
		if (pos > 0)
		{
			for(int i = 0; i < roms.size(); i++)
			{
				if (strstr(roms[i].filename, substr.c_str()))
				{
					part.push_back(roms[i]);
					if (!strcmp(roms[i].filename, str.c_str()))
						disk_pos = disk_len;
					printf("%d.%s\n", (disk_len+1), roms[i].filename);
					disk_len++;
				}
			}
		}
		return part.data();
	}
	ROMDATA *remove(char *str, int cursor, const char *target = 0)
	{
		char *file = 0;
		printf("remove:%s, %d\n\n", str, cursor);
		if (str && str[0])
		{
			file = part[cursor].filename;
			for(int i = 0; i < roms.size(); i++)
			{
				if (!(strcmp(roms[i].filename, file)))
				{
					cursor = i;
					break;
				}
			}
		}
		else
			file = roms[cursor].filename;
		if (removefile(file, target))
		{
			roms.erase(roms.begin()+cursor);
		}
		printf("removed:%s\n", file);
		if (str && str[0])
		{
			return romsearch(str);
		}
		romnum = roms.size();
		return roms.data();
	}
	void select(char* filename)	
	{
// #if !defined(RASPPI)		
// 		char strpath[2048];
// 		char *base = (char *)"z:\\home\\msx\\openMSX";
// 		sprintf(strpath, "copy \"%s/%s/%s/%s\" %s/../good/\n", base, basedir, curdir, filename, base);
// 		char *s = strpath;
// 		while(*s++) *s=(*s=='/' ? '\\' : *s);
// 		system(strpath);
// 		// printf(strpath);
// #endif		
	}
	int getPartNum()
	{
		return part_num;
	}
	// ROMDATA *getlist()
	// {
	// 	return roms.data();
	// }
	bool is_bg_scanning() const { return bg_dir != nullptr; }
	ROMDATA *getRomsData() { return roms.data(); }

	int getFileSize(const char *fname)
	{
		if (!fname || !fname[0]) return 0;
		char fullname[4096];
		snprintf(fullname, sizeof(fullname), "%s%s/%s", basedir, curdir, fname);
		struct stat st;
		if (stat(fullname, &st) == 0)
			return (int)st.st_size;
		return 0;
	}

	bool step_bg_scan(int max_items = 100)
	{
		if (!bg_dir) return false;
		int added = 0;
		int raw = 0;
		struct dirent *entry;
		bool eof = false;
		while (added < max_items && raw < max_items * 5)
		{
			entry = readdir(bg_dir);
			if (!entry)
			{
				eof = true;
				break;
			}
			raw++;
			if (push_dirent(entry))
				added++;
		}
		if (eof)
		{
			closedir(bg_dir);
			bg_dir = nullptr;
		}
		if (added > 0)
		{
			std::sort(roms.begin(), roms.end(), CRPMPLoader::compare);
			romnum = total = roms.size();
		}
		if (eof)
		{
			std::vector<ROMDATA> backup;
			std::copy(roms.begin(), roms.end(), std::back_inserter(backup));
			mm[bg_cdirstr] = backup;
			bg_dir0.clear();
			bg_cdirstr.clear();
		}
		return (added > 0 || eof);
	}

	ROMDATA *romlist(char *dir)
	{
		int k = 0,i =0,d=0,j=0;
		char *fname;
		char fullname[2048];
		char dir0[512];
		char *end;
		vector<ROMDATA> backup;
		ROMDATA *rdata = nullptr;
		close_bg_scan();
		if (!dir || !dir[0])
			strcpy(curdir, "/");
		else
		{
			strcpy(curdir, dir);
		}
		string cdirstr(curdir);
		printf("dir=%s(%d)\n", cdirstr.c_str(), (int)cdirstr.length());
		if (mm.count(cdirstr))
		{
			//printf("backup found.\n");
			roms = mm.find(cdirstr)->second;
			rdata = roms.data();
			romnum = total = roms.size();
			//printf("map: %s ==> %x\n", cdirstr.c_str(), roms);			
			cursor = 0;
		}
		else
		{
			roms.clear();
#if !defined(RASPPI)		
			sprintf(dir0, "%s%s", basedir, curdir);  
			printf("directory=>%s\n", dir0);
			bg_dir0 = dir0;
			bg_cdirstr = cdirstr;
			bg_dir = opendir(dir0);
			if (bg_dir)
			{
				int initial_count = 0;
				int raw = 0;
				struct dirent *entry;
				bool eof = false;
				while (initial_count < 60 && raw < 400)
				{
					entry = readdir(bg_dir);
					if (!entry)
					{
						eof = true;
						break;
					}
					raw++;
					if (push_dirent(entry))
						initial_count++;
				}
				if (eof)
				{
					closedir(bg_dir);
					bg_dir = nullptr;
					bg_dir0.clear();
					bg_cdirstr.clear();
				}
			}
			else
			{
				bg_dir0.clear();
				bg_cdirstr.clear();
			}
#else
			FRESULT fr;     /* Return value */
			DIR dj;         /* Directory search object */
			FILINFO fno;    /* File information */
			FIL File;
			unsigned nBytesRead;
			/* code */
			end = curdir + strlen(curdir)-1;
			if (*end == '/')
				*end = 0;
#if 0				
			fr = f_findfirst(&dj, &fno, curdir, "*");  /* Start to search for ROM files */
			while (fr == FR_OK && fno.fname[0]) {         /* Repeat while an item is found */
				if ((strcasestr(fno.fname, ".rom") || strcasestr(fno.fname, ".mx2") || strcasestr(fno.fname, ".mx1") 
					|| strcasestr(fno.fname, ".dsk") || strcasestr(fno.fname, ".zip")))
				{
					roms.push_back(ROMDATA(fno.fname, 'F', fno.fsize));
				}
				else if ((fno.fattrib & (AM_DIR | AM_HID | AM_SYS) == AM_DIR) && (!(fname[0] == '.') && !strstr(fname, "..")))
				{
					roms.push_back(ROMDATA(fno.fname, 'D', 0));
				}
				fr = f_findnext(&dj, &fno);               /* Search for next item */
			}
			f_closedir(&dj);
#else
			fr = f_opendir(&dj, curdir);
			if (fr == FR_OK)
			{
				while(FR_OK == f_readdir(&dj, &fno) && fno.fname[0])
				{
					if (!(fno.fattrib & AM_HID) && (fno.fattrib & AM_DIR) && (!(fno.fname[0] == '.') && !strstr(fno.fname, "..")))
						roms.push_back(ROMDATA(fno.fname, 'D', 0));
					else if ((strcasestr(fno.fname, ".rom") || strcasestr(fno.fname, ".mx2") || strcasestr(fno.fname, ".mx1") 
						|| strcasestr(fno.fname, ".dsk") || strcasestr(fno.fname, ".zip"))) 
						{
							if (!strcasestr(fno.fname, ".sram"))
								roms.push_back(ROMDATA(fno.fname, 'F', fno.fsize));
						}
					else if (strcasestr(fno.fname, ".lzh"))
					{
						roms.push_back(ROMDATA(fno.fname, 'Z', fno.fsize));
					}
					else if (strcasestr(fno.fname, ".mv2"))
					{
						roms.push_back(ROMDATA(fno.fname, 'V', fno.fsize));
					}
				}
				f_closedir(&dj);
			}			
#endif		
#endif		
			romnum = total = roms.size();
			//printf("files:%d\n", total);
			cursor = 0;
			if (total>0)
			{
				std::sort(roms.begin(), roms.end(), CRPMPLoader::compare);
				rdata = roms.data();
				if (selectedfile[0])
				{
					//printf("selectedfile:%s\n", selectedfile);
					for(i = 0; i < romnum; i++)
					{
						if (!strncmp(rdata[i].filename, selectedfile, strlen(rdata[i].filename)))
						{
							cursor = i;
							break;
						}
					}
					selectedfile[0] = 0;
				}
			}
			if (!bg_dir)
			{
				std::copy(roms.begin(), roms.end(), std::back_inserter(backup));
				mm.insert(std::make_pair(cdirstr, backup));
			}
			//printf("map: %s ==> %x\n", cdirstr.c_str(), backup);			
		}
		//printf("total:%d\n", romnum);
		return rdata;
	}

	static bool compare(ROMDATA a, ROMDATA b)
	{
		if (a.type == 'D' && b.type == 'F')
			return true;
		if (a.type == 'F' && b.type == 'D')
			return false;
		char c0, c1;
		int i = 0;
		while(true){
			c0 = a.filename[i];
			c1 = b.filename[i];
			if (c0 == 0 || c1 == 0)
				break;
			c0 = (c0 >= 'a' && c0 <= 'z') ? c0 - ('a' - 'A') : c0;
			c1 = (c1 >= 'a' && c1 <= 'z') ? c1 - ('a' - 'A') : c1;
			if (c0 == c1)
			{
				i++;
				continue;
			}
			return (c0 < c1);	
		}
		return false;
	}
	int getRomNum()
	{
		return romnum;
	}
	bool loadcompleted()
	{
		return completed;
	}
	char *readcfg()
	{
		char *file = (char*)"zmxdrive.cfg";
		strcpy(cfgpath, file);
		//printf("cfgpath:%s\n", cfgpath);
		return read(cfgpath);		
	}
	bool removefile(char *file, const char *target)
	{
		char strpath[2048];
		sprintf(strpath, "%s/%s/%s", basedir, curdir, file);
		printf("remove file: %s\n", strpath);
#if !defined(RASPPI)
		char targetpath[2048];
		if (!target)
			target = (char *)"noworking";
		sprintf(targetpath, "%s/../%s/%s", basedir, target, file);
		::rename(strpath, targetpath);
		return true;
//		return !::remove(strpath);
#endif
		return true;
	}
	char *read(char *filename)
	{
		FILE *f = NULL;
		str[0] = 0;
#ifdef RASPPI
		char strpath[2048];
		snprintf(strpath, sizeof(strpath), "%s/%s", basedir, filename);
		f = fopen(strpath, "r");
		if (!f) {
			snprintf(strpath, sizeof(strpath), "SD:/%s", filename);
			f = fopen(strpath, "r");
		}
		if (!f) {
			f = fopen(filename, "r");
		}
		if (!f)
			return 0;
		if (fgets(str, 256, f)) {
			char *p = str;
			while (*p) {
				if (*p == '\r' || *p == '\n') {
					*p = 0;
					break;
				}
				p++;
			}
		}
		fclose(f);
#else
		char strpath[2048];
		snprintf(strpath, sizeof(strpath), "%s/%s", basedir, filename);
		printf("strpath:%s\n", strpath);
		f = fopen(strpath, "r");
		if (!f) {
			f = fopen(filename, "r");
		}
		if (f)
		{
			if (fgets(str, 2048, f)) {
				char *p = str;
				while (*p) {
					if (*p == '\r' || *p == '\n') {
						*p = 0;
						break;
					}
					p++;
				}
			}
			fclose(f);
		}
#endif
		//printf("str:%s\n", str);
		return str;
	}
	void writecfg(char * romfilename)
	{
		if (!romfilename) return;
		char romfile[2048];
		const char *fname = (romfilename[0] == '/') ? romfilename + 1 : romfilename;
		const char *cdir = (curdir && strcmp(curdir, "/") == 0) ? "" : curdir;
		if (cdir && cdir[0] != '\0') {
			snprintf(romfile, sizeof(romfile), "/%s/%s", (cdir[0] == '/') ? cdir + 1 : cdir, fname);
		} else {
			snprintf(romfile, sizeof(romfile), "/%s", fname);
		}
		char *p = romfile;
		char *dst = romfile;
		while (*p) {
			*dst++ = *p;
			if (*p == '/') {
				while (*(p + 1) == '/') p++;
			}
			p++;
		}
		*dst = 0;

		printf("[writecfg] saving '%s' to '%s/%s'\n", romfile, basedir, cfgpath);
#if defined(RASPPI)
		char strpath[2048];
		snprintf(strpath, sizeof(strpath), "%s/%s", basedir, cfgpath);
		FILE *f = fopen(strpath, "w+");
		if (f) {
			fputs(romfile, f);
			fputs("\n", f);
			fclose(f);
		}
		snprintf(strpath, sizeof(strpath), "SD:/%s", cfgpath);
		f = fopen(strpath, "w+");
		if (f) {
			fputs(romfile, f);
			fputs("\n", f);
			fclose(f);
		}
#else
		char strpath[2048];
		snprintf(strpath, sizeof(strpath), "%s/%s", basedir, cfgpath);
		FILE *f = fopen(strpath, "w+");
		if (f) {
			fputs(romfile, f);
			fputs("\n", f);
			fclose(f);
		}
		FILE *f2 = fopen(cfgpath, "w+");
		if (f2) {
			fputs(romfile, f2);
			fputs("\n", f2);
			fclose(f2);
		}
#endif	
	}
	void fileWrite(char *filename, char data[])
	{
#if defined(RASPPI) && !defined(VFS)
		FILE *f = fopen(filename, "a");
		if (!f)
			return;
		fputs(data, f);
		fclose(f);
#else
		FILE *f;
		size = 0;
		size = 0; 																																								
		char path[2048];
		sprintf(path, "%s%s", basedir, filename);
		f = fopen(path, "w");
		fputs(data, f);
		fclose(f);
#endif	
	}
	unsigned char *fileRead(char * filename, bool loading=true)
	{
		unsigned char *target = rom;
#if defined(RASPPI) && !defined(VFS)
		FILE *f;
		size = 0;
		sprintf(path, "%s/%s", curdir, filename);
		printf("path=%s\n", path);
		f = fopen(path, "rb");
		if (!f) {
			return 0;
		}
		while (true)
		{
			size_t nBytesRead = fread(target + size, 1, readlen, f);
			size += nBytesRead;
			if (nBytesRead < readlen)		// EOF?
			{
				break;
			}
		}
		fclose(f);
#else
		FILE *f = fopen(filename, "rb");
		size = 0;
		if (f) {
			strncpy(path, filename, sizeof(path) - 1);
		} else {
			const char *fname = (filename && filename[0] == '/') ? filename + 1 : filename;
			const char *cdir = (curdir && strcmp(curdir, "/") == 0) ? "" : curdir;
			if (cdir && cdir[0] != '\0') {
				snprintf(path, sizeof(path), "%s/%s/%s", basedir, (cdir[0] == '/') ? cdir + 1 : cdir, fname);
			} else {
				snprintf(path, sizeof(path), "%s/%s", basedir, fname);
			}
			// Clean up any double slashes
			char *p = path;
			char *dst = path;
			while (*p) {
				*dst++ = *p;
				if (*p == '/') {
					while (*(p + 1) == '/') p++;
				}
				p++;
			}
			*dst = 0;
			f = fopen(path, "rb");

			// If still failed, try with /media/fat/ prefix
			if (!f && filename[0] != '/') {
				char fat_path[2048];
				snprintf(fat_path, sizeof(fat_path), "/media/fat/%s", filename);
				f = fopen(fat_path, "rb");
				if (f) strncpy(path, fat_path, sizeof(path) - 1);
			}
		}

		printf("[ZMX] fileRead opening path: %s (f=%p)\n", path, f);
		if (f)
		{
			fseek(f, 0L, SEEK_END);
			size = ftell(f);
			fseek(f, 0L, SEEK_SET);
			if (size > (int)MAX_ROMSIZE) {
				printf("Warning: size %d exceeds MAX_ROMSIZE, clamping to %d\n", size, (int)MAX_ROMSIZE);
				size = MAX_ROMSIZE;
			}
			if (size > 0) {
				fread(target, 1, size, f);
			}
			fclose(f);
			printf("[ZMX] Loaded ROM successfully: %s (%d bytes)\n", path, size);
			fflush(stdout);
		} else {
			printf("[ZMX] ERROR: fopen failed for '%s' (filename='%s')\n", path, filename);
			size = 0;
			return 0;
		}
#endif	
#if defined(ZIP_SUPPORT)
		char multiplefiles[2048];
		if (strcasestr(filename, ".zip"))
		{
			printf("zip file: %s(%d)\n", filename, size);
			unzip(rom);
			if (disk_len == 0)
			{
				multidisks = NULL;
				if (strcasestr(romname, ".dsk") && strcasestr(filename, "disk "))
				{
					multidisks = multidisksearch(romname);
				}
			}
		} else if (strcasestr(filename, ".lzh"))
		{
			printf("lzh file: %s(%d)\n", filename, size);
			unlzh(rom, loading);
		}
#endif	
		return rom;
	}
	char *get_disk_title()
	{
		char strbuf[512];
		title[0] = 0;
		if (multidisks)
		{
			for(int i=0; i < disk_len; i++)
			{
				strbuf[0] = 0;
				sprintf(strbuf, "%d. %s", (i+1), multidisks[i].filename);
				if (i == disk_pos) 
					strcat(strbuf, "(*)");
				strcat(strbuf, "\n\r");
				strcat(title, strbuf);
			}
		}
		else
		{
			strcat(title, romname);
		}
		// printf("%s", title);
		return title;
	}
	void unxz(unsigned char *rom)
	{
		memcpy(compressed, rom, size);
		//XzDecode(compressed, size, rom, (uint32_t*)&size);
	}
	ROMDATA *getcompfiles(char *file) {
		// char filename[256];
		// sprintf(filename, ".%s%s", curdir, file);
		// printf("list of lzh:%s\n", filename);
		launch = false;
		fileRead(file, false);
		printf("romfile:%s, size:%d\n", romname, size);
		compfiles_no = compfiles.size();
		return compfiles.data();
	}
	RPMP * loadrom(bool flag)
	{
		this->flag = !flag;
		printf("loadRPMP: %s, %d\n", romname, size);
		return loadRPMP(rom, size, getRomType(romname));
	}
	void unlzh(unsigned char *rom, bool loading=true)
	{
		LHAInputStream *stream;
		LHAReader *reader;
		LHAFileHeader *header;
		memcpy(compressed, rom, size);
		compfiles.clear();
		stream = lha_input_stream_from_mem((const char*)compressed, size);
		reader = lha_reader_new(stream);
		for (;;) {
			header = lha_reader_next_file(reader);
			if (header == NULL) {
				break;
			}
			strcpy(romname, header->filename);
			size = header->length;
			// printf("%s, %d\n", romname, size);
			if (strcasestr(romname, ".rom") || strcasestr(romname, ".dsk")) {
				lha_reader_read(reader, rom, size);
				// FILE *f = fopen(romname, "wb");
				// fwrite(rom, size, 1, f);
				// fclose(f);
				launch = true;
				break;
			}
			// strcpy(filename, header->filename);
			compfiles.push_back(ROMDATA(header->filename, 'F', header->length));
			if (!strcmp(header->compress_method, LHA_COMPRESS_TYPE_DIR)) {
				continue;
			}
			// decompress_file(reader);
			// break;
		}
		lha_reader_free(reader);
		lha_input_stream_free(stream);
	}
	void unzip(unsigned char *rom)
	{
		void *p;
		int no = 0;
		char unzipfile[2048];
		size_t uncomp_size; 
		mz_zip_archive zip;
		mz_zip_archive_file_stat fstat;
		memset(&zip, 0, sizeof(zip));
		memcpy(compressed, rom, size);
		printf("size:%d\n", size);
		if (mz_zip_reader_init_mem(&zip, (const void*) compressed, size, MZ_DEFAULT_COMPRESSION))
		{
			mz_uint file_count = mz_zip_reader_get_num_files(&zip);
			printf("mz_zip_reader_init_mem:%d\n",file_count);
			for (mz_uint no = 0;no < file_count; no++)
			{
				memset(&fstat, no, sizeof(fstat));
				if (!mz_zip_reader_file_stat(&zip, no, &fstat))
				{
					printf("mz_zip_reader_file_stat() failed!\n");
					mz_zip_reader_end(&zip);
					// return EXIT_FAILURE;
					continue;
				}
				size = fstat.m_uncomp_size;
				printf("Filename: \"%s\", Uncompressed size: %u, Compressed size: %u\n", fstat.m_filename, (uint32_t)fstat.m_uncomp_size, (uint32_t)fstat.m_comp_size);

				int filename_buf_size = 2048;
				if (!mz_zip_reader_get_filename(&zip, no, unzipfile, filename_buf_size)) {
					// printf("파일 %u: 이름 가져오기 실패\n", no);
					continue;
				}
				if ((strcasestr(unzipfile, ".rom") || strcasestr(unzipfile, ".mx2")
					|| strcasestr(unzipfile, ".mx1") || strcasestr(unzipfile, ".dsk")) || !strcasestr(unzipfile, "."))
				{
					if (!mz_zip_reader_extract_to_mem(&zip, no, rom, MAX_ROMSIZE, MZ_DEFLATED))
					{
						printf("fatal error:%d\n", mz_zip_get_last_error(&zip));
						exit(0);
					}
					// memcpy(rom, p, size = uncomp_size);			
					printf("unzip file:%s(%d)\n", unzipfile, size);
					// for(int i = 0; i < 512; i++)
					// 	printf("%02x ", rom[i]);
					// printf("\n");
					strcpy(romname, unzipfile);
					// }
					break;
				} else 
				{
					continue;
				}
				mz_zip_reader_end(&zip);
			}
		}
	}	
	RomType getRomType(char *romname)
	{
//		this->romname = romname;
		//printf("getname:%s\n", romname);
		if (strcasestr(romname, ".dsk") || ((*(uint16_t *)rom) == 0xfeeb))
			return ROM_DSK2ROM;
		// else if (strstr(romname, "SCC"))
		//  	return ROM_KONAMI_SCC;
		return ROM_UNKNOWN;
	}
	RPMP * load(char *name, bool flag)
	{
		char filename[2048];
		romname[0] = 0;
		disk_len = 0;
		disk_pos = 0;	
		this->flag = !flag;
		// sprintf(filename, "%s/%s", curdir, name);
		//printf("loading.. %s\n", filename);
		if (!romname[0])
			strcpy(romname, name);
		unsigned char *rom = fileRead(name);
		if (!rom || size <= 0) {
			printf("[ZMX] load: Failed to read ROM data (size=%d)\n", size);
			return NULL;
		}
		return loadRPMP(rom, size, getRomType(romname));
	}
	uint16_t getExecAddr()
	{
		return exec_addr;
	}
	RPMP * loadRPMP(unsigned char *rom, int size, RomType romtype=ROM_UNKNOWN)
	{
		RPMP *m0 = NULL;
		int ram = 0;
		printf("loadRPMP:%02x,%02x(type=%d,size=%d)\n", *rom, *(rom+1), romtype, size);
		exec_addr = rom[2] + (rom[3] << 8);
		if (rom[0xf] == 4)
			romtype = ROM_ASCII8;
		else if (romtype == ROM_UNKNOWN)
			romtype = guessRomType((char *)rom, size);
		switch (romtype)
		{
			case ROM_ASCII16:
				m0 = new MapperAscii16k(rom, size);
				break;
			case ROM_ASCII16_2:
				m0 = new MapperAscii16k_2(rom, size);
				break;
			case ROM_ASCII8:
				m0 = new MapperAscii8k(rom, size);
				break;
			case ROM_KOEI_8:
				m0 = new MapperAscii8(rom, size, MapperAscii8::KOEI_8, romname);
				break;
			case ROM_KONAMI:
				m0 = new MapperKonami4(rom, size);
				break;
			case ROM_KONAMI_SCC:
				m0 = new MapperKonami5(rom, size);
				break;
			case ROM_GAME_MASTER2:
				m0 = new MapperGameMaster2(rom, size);
				break;
			case ROM_SUPERLODERUNNER:
				m0 = new SuperLodeRunner2(rom, size);
				break;
			case ROM_R_TYPE:
				m0 = new MapperRType(rom, size);
				break;
			case ROM_ZEMINA80IN1:
				m0 = new MapperZemina80(rom, size);
				break;
			case ROM_ZEMINA90IN1:
				m0 = new MapperZemina90(rom, size);
				break;
			case ROM_ZEMINA126IN1:
				m0 = new MapperZemina126(rom, size);
				break;
			case ROM_GENERIC_8KB:
				m0 = new MapperGeneric8k(rom, size);
				break;	
			case ROM_GENERIC_16KB:
				m0 = new MapperGeneric16k(rom, size);
				break;	
			case ROM_CROSS_BLAIM:
				m0 = new MapperCrossBlaim(rom, size);
				break;
			case ROM_HOLY_QURAN:
				m0 = new MapperHolyQuran(rom, size);
				break;
			case ROM_MSXWRITE:
				m0 = new MapperMSXWrite(rom, size);
				break;
			case ROM_WD2793:
//				m0 = new ToshibaFDC(rom, size);
				break;
			case ROM_ASCII8_8:
//				m0 = new MapperAscii8k(rom, size);
				m0 = new MapperAscii8(rom, size, MapperAscii8::ASCII8_2, romname);
				break;
			case ROM_ROOKIEDRIVE:
//				m0 = new RookieDrive(rom, size);
				break;
			case ROM_DSK2ROM:
			    unsigned char S1[41];
				SHA1((char *)S1,(const char*)rom,size);
				printf("0x%02x,0x%02x,0x%02x,0x%02x\n", S1[0], S1[1], S1[2], S1[3]);
				if(*(int *)S1)
				{
					int i = 0;
					for(i = 0; (*(int *) &sha0disk[i]) != -1; i+=6)
					{
						if ((*(int *)&sha0disk[i]) == (*(int *)S1))
						{
							// printf("%02x%02x%02x%02x, %d,  %d\n", sha0disk[i], sha0disk[i+1], sha0disk[i+2], sha0disk[i+3], sha0disk[i+4], sha0disk[i+5]);
							flag = !flag ? flag : !sha0disk[i+4];
							ram = extram ? sha0disk[i+5] : 0;
						}
					}
				}	
				if (flag)
				{
					m0 = new RPMPDrive(rom, size, get_disk_title(), ram, this);
				}
				else
					m0 = new DSK2ROM(rom, size);
				exec_addr = m0->getExecAddr();
				break;
			case ROM_MSX4EVER_DISK:
				m0 = new RPMPDrive(rom, size);
				// m0 = new DSK2ROM(rom, size);
				break;
			case ROM_HARRY_FOX:
				m0 = new MapperHarryFox(rom, size);
				break;
			// case ROM_MEGAFLASHROMSCCPLUS:
			// 	m0 = new MapperSccPlus(rom, size);
			// 	break;
			case ROM_NORMAL_START0:
				m0 = new SimpleROM(rom, size, 0);
				break;
			case ROM_MIRRORED:
				m0 = new MapperMirrored(rom, size);
				exec_addr = 0;
				break;
			case ROM_NORMAL:
			default:
				m0 = new SimpleROM(rom, size, 1);
				break;
		}
		if (m0)
		{
			if (m0->size == 0)
				m0->size = size;
			m0->setFileName(romname);
			if (sizeof(ROMTYPE)/sizeof(char*) > romtype)
			{
				m0->setMapperName(ROMTYPE[romtype]);
				printf("romtype: %s(%d), exec_addr = 0x%04x\n", ROMTYPE[romtype], romtype, exec_addr);
			}
			else if (romtype == ROM_PAGE2)
			{
				m0->setMapperName("ROM_PAGE2");
				printf("romtype: ROM_PAGE2(%d), exec_addr = 0x%04x\n", romtype, exec_addr);
			}
			for(int i = 0; i < 16; i++)
				printf("%02x ", rom[i]);
			printf("\n");
		}
		return m0;
	}
	void open_mv2(char *filename)
	{
		writecfg(filename);
		const char *fname = (filename && filename[0] == '/') ? filename + 1 : filename;
		const char *cdir = (curdir && strcmp(curdir, "/") == 0) ? "" : curdir;
		if (cdir[0] != '\0') {
			snprintf(path, sizeof(path), "%s/%s/%s", basedir, cdir, fname);
		} else {
			snprintf(path, sizeof(path), "%s/%s", basedir, fname);
		}
		// Clean up any double slashes
		char *p = path;
		char *dst = path;
		while (*p) {
			*dst++ = *p;
			if (*p == '/') {
				while (*(p + 1) == '/') p++;
			}
			p++;
		}
		*dst = 0;

		if (mv2)
			fclose(mv2);
		mv2 = fopen(path, "rb");
		if (!mv2 && strncmp(basedir, "SD:", 3) == 0) {
			char fallback[2048];
			snprintf(fallback, sizeof(fallback), "SD:/roms/%s", fname);
			mv2 = fopen(fallback, "rb");
			if (!mv2) {
				snprintf(fallback, sizeof(fallback), "SD:/%s", fname);
				mv2 = fopen(fallback, "rb");
			}
			if (mv2) {
				printf("[open_mv2] fallback opened: %s\n", fallback);
				strncpy(path, fallback, sizeof(path) - 1);
			}
		}
		if (mv2) {
			setvbuf(mv2, s_mv2Buf, _IOFBF, sizeof(s_mv2Buf));
			printf("[open_mv2] successfully opened: %s (buffered %zu KB)\n", path, sizeof(s_mv2Buf) / 1024);
		} else {
			printf("[open_mv2] ERROR: failed to open '%s'\n", path);
		}
	}
	void close_mv2()
	{
		if (mv2)
		{
			fclose(mv2);
			mv2 = NULL;
		}
	}
	const void *read_mv2(void *dest = NULL)
	{
		if (!mv2)
			return NULL;
		void *target = dest ? dest : MV2_DATA;
		int bytes = fread(target, 1, 0x4000, mv2);
		if (bytes <= 0)
		{
			fclose(mv2);
			mv2 = NULL;
			return NULL;
		}
		// printf("read_frame:%d bytes\n", bytes);
		return target;
	}	
	enum RomType guessRomType(char * rom, int size)
	{
		RomType type;
		if (size == 0) {
			return ROM_NORMAL;
		}
		const uint8_t* data = (const uint8_t* )rom;
//		unsigned short *wrom = (unsigned short *)rom;
	    unsigned char S1[41];//,S2[41];
		enum RomType  remap[] = {
			ROM_GENERIC_8KB, // 0
			ROM_GENERIC_16KB,  // 1
			ROM_KONAMI_SCC, // 2
			ROM_KONAMI, // 3
			ROM_ASCII8, // 4
			ROM_ASCII16, // 5
			ROM_GAME_MASTER2, // 6
			ROM_KOEI_8, // 7
			ROM_SUPERLODERUNNER, // 8
			ROM_NORMAL, // 9
			ROM_R_TYPE, // 10
			ROM_ZEMINA80IN1, // 11
			ROM_CROSS_BLAIM, // 12
			ROM_ASCII16_2, // 13
			ROM_HOLY_QURAN, // 14
			ROM_KONAMI_ULTIMATE_COLLECTION, // 15
			ROM_MSXWRITE, // 16
			ROM_ASCII8_8, // 17
			ROM_WD2793, // 18
			ROM_ROOKIEDRIVE, // 19
			ROM_FLOPPY, // 20
			ROM_DSK2ROM, // 21
			ROM_NORMAL_START0, //22
			ROM_MIRRORED,// 23
			ROM_ZEMINA90IN1,//24
			ROM_HARRY_FOX,//25
			ROM_MEGAFLASHROMSCCPLUS,//26
			ROM_MSX4EVER_DISK,//27
			ROM_ZEMINA126IN1,//28
			ROM_END_OF_UNORDERED_LIST};

		typedef struct
		{
			unsigned int sha0;
			char romtype;
			char autostart;
			short unused;
		} CartInfo;
		/* Compute ROM's SHA1 */
		SHA1((char *)S1, rom, size);
		// printf("SHA1:%02x%02x%02x%02x\n", S1[0], S1[1], S1[2], S1[3]);
		printf("0x%02x,0x%02x,0x%02x,0x%02x:", S1[0], S1[1], S1[2], S1[3]);
		// printf("0x%02x,0x%02x,0x%02x,0x%02x:", sha0[0], sha0[1], sha0[2], sha0[3]);
		unsigned int cartinfo = *(int *)S1;
		CartInfo *info = (CartInfo *)sha0;
		for (int i = 0; i < sizeof(sha0) / sizeof(CartInfo); i++)
		{
			// printf("%d:%08x,%d,%d,%08x\n", i, info[i].sha0, info[i].romtype, info[i].autostart, cartinfo);
			if (info[i].sha0 == cartinfo)
			{
				// sha1 = cartinfo;
				if (info[i].autostart == 0)
					exec_addr = 0;
				printf("romtype=%d, remap=%d, autostart=%d\n", info[i].romtype, remap[info[i].romtype], info[i].autostart);
				return remap[info[i].romtype];
			}
		}
		printf("no database, guessing...\n");
		if (size < 0x10000) {
			if ((size <= 0x4000) &&
			           (data[0] == 'A') && (data[1] == 'B')) {
				uint16_t initAddr = data[2] + 256 * data[3];
				uint16_t textAddr = data[8] + 256 * data[9];
				if ((textAddr & 0xC000) == 0x8000) {
					if ((initAddr == 0) ||
					    (((initAddr & 0xC000) == 0x8000) &&
					     (data[initAddr & (size - 1)] == 0xC9))) {
						return ROM_PAGE2;
					}
				}
			}
			// not correct for Konami-DAC, but does this really need
			// to be correct for _every_ rom?
			//if (wrom[7] == 0)
			//	rom[0] = 0;
			return ROM_NORMAL;
		} else if (size == 0x10000 && !((data[0] == 'A') && (data[1] == 'B'))) {
			// 64 kB ROMs can be plain or memory mapped...
			// check here for plain, if not, try the auto detection
			// (thanks for the hint, hap)
			return ROM_MIRRORED;
		} else {
			//  GameCartridges do their bankswitching by using the Z80
			//  instruction ld(nn),a in the middle of program code. The
			//  adress nn depends upon the GameCartridge mappertype used.
			//  To guess which mapper it is, we will look how much writes
			//  with this instruction to the mapper-registers-addresses
			//  occur.
			unsigned typeGuess[ROM_END_OF_UNORDERED_LIST] = {}; // 0-initialized
			for (int i = 0; i < size - 3; ++i) {
				if (data[i] == 0x32) {
					uint16_t value = data[i + 1] + (data[i + 2] << 8);
					switch (value) {
					case 0x4001:
						typeGuess[ROM_ZEMINA126IN1]++;
						break;
					case 0x5000:
					case 0x9000:
					case 0xb000:
						typeGuess[ROM_KONAMI_SCC]++;
						break;
					case 0x4000:
						typeGuess[ROM_KONAMI]++;
						typeGuess[ROM_ZEMINA126IN1]++;
						break;
					case 0x8000:
					case 0xa000:
						typeGuess[ROM_KONAMI]++;
						break;
					case 0x6800:
					case 0x7800:
						typeGuess[ROM_ASCII8]++;
						break;
					case 0x6000:
						typeGuess[ROM_KONAMI]++;
						typeGuess[ROM_ASCII8]++;
						typeGuess[ROM_ASCII16]++;
						break;
					case 0x7000: 
						typeGuess[ROM_KONAMI_SCC]++;
						typeGuess[ROM_ASCII8]++;
						typeGuess[ROM_ASCII16]++;
						break;
					case 0x77ff:
						typeGuess[ROM_ASCII16]++;
						break;
					}
				}
			}
			if (typeGuess[ROM_ASCII8]) typeGuess[ROM_ASCII8]--; // -1 -> max_int
			type = ROM_GENERIC_8KB;
			for (int i = 0; i < ROM_END_OF_UNORDERED_LIST; ++i) {
				// debug: fprintf(stderr, "%d: %d\n", i, typeGuess[i]);
				if (typeGuess[i] && (typeGuess[i] > typeGuess[type])) {
					type = (RomType) i;
				}
			}
			// in case of doubt we go for type ROM_GENERIC_8KB
			// in case of even type ROM_ASCII16 and ROM_ASCII8 we would
			// prefer ROM_ASCII16 but we would still prefer ROM_GENERIC_8KB
			// above ROM_ASCII8 or ROM_ASCII16
			if ((type == ROM_ASCII16) &&
			    (typeGuess[ROM_GENERIC_8KB] == typeGuess[ROM_ASCII16])) {
				type = ROM_GENERIC_8KB;
			}
		}
		return type;
	}
	static char *
	strcasestr(const char *s, const char *find)
	{
		char c, sc;
		size_t len;
		if ((c = *find++) != 0) {
			c = (char)tolower((unsigned char)c);
			len = strlen(find);
			do {
				do {
					if ((sc = *s++) == 0)
						return (NULL);
				} while ((char)tolower((unsigned char)sc) != c);
			} while (strncasecmp(s, find, len) != 0);
			s--;
		}
		return ((char *)s);
	}
	static char tolower(unsigned char c)
	{
		if ((c >= 'A') && (c <= 'Z'))
		{
			c = c - 'A' + 'a';
		}
		return c;
	}
};
