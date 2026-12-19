
#define MSX_KEY_UP 30
#define MSX_KEY_DOWN 31
#define MSX_KEY_LEFT 29
#define MSX_KEY_RIGHT 28
#define MSX_KEY_ENTER 13
#define MSX_KEY_ESC 27
#define MSX_KEY_TAB 9
#define MSX_KEY_BS 8
#define MSX_KEY_HOME 0xb
#define MSX_KEY_INS 0x12
#define MSX_KEY_DEL 0x7f
#define MSX_KEY_SELECT 0x18
#define CMD_ADDR 0x3fff

#if defined(RASPPI)
// #define printf addstrf
#endif

#include <sys/time.h>
#include <unistd.h>
#include "zmxbus.h"

static inline int get_mister_mapper_type(const char *name) {
	if (!name) return MISTER_MAPPER_PLAIN;
	if (strstr(name, "GENERIC_8KB") || strstr(name, "Generic8")) {
		return MISTER_MAPPER_GENERIC8;
	}
	if (strstr(name, "Ascii8") || strstr(name, "ASCII8") || strstr(name, "ASCII 8") ||
	    strstr(name, "KOEI") || strstr(name, "PADIAL8") || strstr(name, "WIZARDRY") ||
	    strstr(name, "HALNOTE")) {
		return MISTER_MAPPER_ASCII8;
	}
	if (strstr(name, "Ascii16") || strstr(name, "ASCII16") || strstr(name, "ASCII 16") ||
	    strstr(name, "GENERIC_16KB") || strstr(name, "R_TYPE") || strstr(name, "MSXWRITE") ||
	    strstr(name, "CROSS_BLAIM") || strstr(name, "HARRY_FOX") || strstr(name, "PADIAL16")) {
		return MISTER_MAPPER_ASCII16;
	}
	if (strstr(name, "SCC") || strstr(name, "Scc") || strstr(name, "Konami5") || strstr(name, "KONAMI5") ||
	    strstr(name, "MANBOW2") || strstr(name, "MAJUTSUSHI") || strstr(name, "SYNTHESIZER") ||
	    strstr(name, "REPRO_CARTRIDGE") || strstr(name, "KONAMI_ULTIMATE")) {
		return MISTER_MAPPER_KONAMI_SCC;
	}
	if (strstr(name, "Konami") || strstr(name, "KONAMI") || strstr(name, "Konami4") ||
	    strstr(name, "ZEMINA") || strstr(name, "GAME_MASTER2") || strstr(name, "HOLY_QURAN") ||
	    strstr(name, "SUPERLODERUNNER")) {
		return MISTER_MAPPER_KONAMI4;
	}
	return MISTER_MAPPER_PLAIN;
}

class CRPMPROM16 :  public RPMP {
private:
	CRPMPLoader *fs;
	int cursor;
	int subcursor = 0;
	int substart = 0;
	int start = -1;
	int romnum;
	bool ralign = false;
	int msxver = 0;
	char **allfiles;
	char *files[0x100]; 
	char order = 'A';
	char *curfile; 
	char string[16];
	char *path[100];
	int idx = 0;
	int depth = 0;
	int frame = 0;
	const int LINES = 19;
	ROMDATA *roms = nullptr;
	int cno = 0;
	ROMDATA *compfiles = nullptr;
	char directory[2048];
	uint8_t internalROM[0x8000];
	bool execute = false;
	bool m4edisk = false;
	bool play = false;
	uint8_t mv2_prefetch_buf[0x4000];
	int16_t mv2_prefetch_pcm[4096 * 2];
	size_t mv2_prefetch_pcm_samples = 0;
	int mv2_active_bank = 0;
	bool mv2_bank_ready = false;
	bool mv2_need_prefetch = false;
	bool mv2_eof_pending = false;
	uint64_t mv2_perf_frames = 0;
	uint64_t mv2_perf_fallback = 0;
	uint64_t mv2_perf_read_us = 0;
	uint64_t mv2_perf_mp3_us = 0;
	uint64_t mv2_perf_spi_us = 0;
	uint64_t mv2_perf_wait_us = 0;
	uint64_t mv2_perf_pcm_samples = 0;
	struct timeval mv2_last_tv = {0, 0};
	uint64_t mv2_start_us = 0;
	uint64_t mv2_audio_sent_samples = 0;
	char *message = 0;

	static uint64_t mv2_now_us()
	{
		struct timeval tv;
		gettimeofday(&tv, nullptr);
		return (uint64_t)tv.tv_sec * 1000000ULL + (uint64_t)tv.tv_usec;
	}

	uint64_t mv2_audio_buffered_samples()
	{
		int hw_level = zmx_get_mv2_audio_level();
		if (hw_level >= 0) {
			return (uint64_t)hw_level;
		}
		if (mv2_start_us == 0) return 0;
		uint64_t now = mv2_now_us();
		uint64_t elapsed_samples = ((now - mv2_start_us) * 44101ULL) / 1000000ULL;
		if (mv2_audio_sent_samples <= elapsed_samples) {
			mv2_start_us = now;
			mv2_audio_sent_samples = 0;
			return 0;
		}
		return mv2_audio_sent_samples - elapsed_samples;
	}

	void mv2_pump_audio()
	{
		if (!play || !zmx_has_mv2_callback()) return;
		uint64_t buffered = mv2_audio_buffered_samples();
		// FPGA pcm_fifo holds 8192 stereo samples (~185.7ms); keep it steadily at 4000..5500 samples (90..125ms)
		while (buffered < 4500) {
			size_t want = (size_t)(5500 - buffered);
			if (want > 1024) want = 1024;
			size_t n = pop_mp3_pcm(mv2_prefetch_pcm, want);
			if (n == 0) break;
			uint64_t t0 = mv2_now_us();
			zmx_send_mv2_frame(nullptr, 0, mv2_prefetch_pcm, (int)n);
			if (mv2_start_us == 0) mv2_start_us = mv2_now_us();
			mv2_perf_spi_us += (mv2_now_us() - t0);
			mv2_audio_sent_samples += n;
			mv2_perf_pcm_samples += n;
			buffered += n;
		}
	}

	bool mv2_prepare_and_send(int bank)
	{
		uint64_t t0 = mv2_now_us();
		const void *p = fs->read_mv2(mv2_prefetch_buf);
		uint64_t t1 = mv2_now_us();
		if (!p) {
			return false;
		}
		play_mp3(mv2_prefetch_buf + (0xb200 - 0x8000), 0x0e00);
		uint64_t t2 = mv2_now_us();
		zmx_send_mv2_frame(mv2_prefetch_buf, bank, nullptr, 0);
		uint64_t t3 = mv2_now_us();
		mv2_perf_read_us += (t1 - t0);
		mv2_perf_mp3_us  += (t2 - t1);
		mv2_perf_spi_us  += (t3 - t2);
		mv2_pump_audio();
		return true;
	}

	void mv2_idle_prefetch()
	{
		if (play && curfile) {
			mv2_pump_audio();
			if (mv2_need_prefetch && !mv2_bank_ready && !mv2_eof_pending) {
				if (mv2_prepare_and_send(mv2_active_bank ^ 1)) {
					mv2_bank_ready = true;
				} else {
					mv2_eof_pending = true;
				}
				mv2_need_prefetch = false;
			}
		}
	}

	void mv2_log_perf()
	{
		mv2_perf_frames++;
		if ((mv2_perf_frames % 30) == 0) {
			struct timeval tv;
			gettimeofday(&tv, nullptr);
			uint64_t now = (uint64_t)tv.tv_sec * 1000000ULL + (uint64_t)tv.tv_usec;
			uint64_t prev = (uint64_t)mv2_last_tv.tv_sec * 1000000ULL + (uint64_t)mv2_last_tv.tv_usec;
			double frame_ms = (prev > 0 && now > prev) ? ((double)(now - prev) / 30000.0) : 0.0;
			double fps = (frame_ms > 0.0) ? (1000.0 / frame_ms) : 0.0;
			mv2_last_tv = tv;
			FILE *pf = fopen("/tmp/zmx_mv2_perf.log", "w");
			if (pf) {
				fprintf(pf, "frames=%llu fps=%.2f frame_ms=%.2f read_ms=%.2f mp3_ms=%.2f spi_ms=%.2f wait_ms=%.2f pcm_samp=%.1f fallback=%llu\n",
					(unsigned long long)mv2_perf_frames, fps, frame_ms,
					(double)mv2_perf_read_us / 30000.0,
					(double)mv2_perf_mp3_us / 30000.0,
					(double)mv2_perf_spi_us / 30000.0,
					(double)mv2_perf_wait_us / 30000.0,
					(double)mv2_perf_pcm_samples / 30.0,
					(unsigned long long)mv2_perf_fallback);
				fclose(pf);
			}
			mv2_perf_read_us = 0;
			mv2_perf_mp3_us = 0;
			mv2_perf_spi_us = 0;
			mv2_perf_wait_us = 0;
			mv2_perf_pcm_samples = 0;
		}
	}

	void mv2_advance_frame(bool set_cmd_status)
	{
		if (zmx_has_mv2_callback()) {
			mv2_pump_audio();
			// If decoded+FPGA audio queue is >150ms ahead of real-time, pace video to match audio speed
			uint64_t tw0 = mv2_now_us();
			while (play && set_cmd_status && (get_mp3_queued_samples() + mv2_audio_buffered_samples() > 6615)) {
				usleep(1000);
				mv2_pump_audio();
			}
			mv2_perf_wait_us += (mv2_now_us() - tw0);
			mv2_log_perf();
			if (mv2_bank_ready) {
				mv2_active_bank ^= 1;
				zmx_swap_mv2_bank(mv2_active_bank);
				mv2_bank_ready = false;
				mv2_need_prefetch = true;
				if (set_cmd_status) ROM[CMD_ADDR] = 4;
				return;
			}
			if (mv2_eof_pending) {
				ROM[CMD_ADDR] = 0;
				play = false;
				mv2_need_prefetch = false;
				mv2_eof_pending = false;
				fs->close_mv2();
				zmx_mv2_stop_notify();
				return;
			}
			mv2_perf_fallback++;
			int next_bank = mv2_active_bank ^ 1;
			if (mv2_prepare_and_send(next_bank)) {
				mv2_active_bank = next_bank;
				zmx_swap_mv2_bank(mv2_active_bank);
				mv2_need_prefetch = true;
				if (set_cmd_status) ROM[CMD_ADDR] = 4;
			} else {
				ROM[CMD_ADDR] = 0;
				play = false;
				mv2_need_prefetch = false;
				fs->close_mv2();
				zmx_mv2_stop_notify();
			}
		} else {
			const void *p = fs->read_mv2(this->ROM + 0x4000);
			if (p) {
				play_mp3(ROM + (0xb200 - 0x4000), 0x0e00);
				if (set_cmd_status) ROM[CMD_ADDR] = 1;
			} else if (set_cmd_status) {
				ROM[CMD_ADDR] = 0;
				play = false;
				fs->close_mv2();
			}
		}
	}
	bool mapper_menu = false;
	int mapper_cursor = 0;
	std::map<std::string, int> manual_mappers;

	static const char *hw_mapper_name(int id)
	{
		switch (id) {
			case 0: return "KONAMI_SCC";
			case 1: return "ASCII8";
			case 2: return "KONAMI4";
			case 3: return "ASCII16";
			case 4: return "PLAIN";
			case 5: return "GENERIC8";
			default: return "Auto";
		}
	}

	void load_manual_mappers()
	{
		manual_mappers.clear();
		FILE *f = fopen("/media/fat/zmxmapper.cfg", "r");
		if (!f) return;
		char line[512];
		while (fgets(line, sizeof(line), f)) {
			char *tab = strchr(line, '\t');
			if (!tab) continue;
			*tab = 0;
			int id = atoi(tab + 1);
			if (id >= 0 && id <= 5) {
				manual_mappers[std::string(line)] = id;
			}
		}
		fclose(f);
	}

	void save_manual_mappers()
	{
		FILE *f = fopen("/media/fat/zmxmapper.cfg", "w");
		if (!f) return;
		for (auto &kv : manual_mappers) {
			fprintf(f, "%s\t%d\n", kv.first.c_str(), kv.second);
		}
		fclose(f);
	}

	int get_manual_mapper(const char *fname)
	{
		if (!fname) return -1;
		auto it = manual_mappers.find(std::string(fname));
		return (it != manual_mappers.end()) ? it->second : -1;
	}

	void set_manual_mapper(const char *fname, int id)
	{
		if (!fname) return;
		if (id < 0 || id > 5) manual_mappers.erase(std::string(fname));
		else manual_mappers[std::string(fname)] = id;
		save_manual_mappers();
	}

	static void put_scr_line(char *dst, const char *txt)
	{
		int len = (int)strlen(txt);
		if (len > 38) len = 38;
		memcpy(dst, txt, len);
	}

	RPMP *rpmp0 = 0;
	uint16_t exec_addr = 0;
	long lastms = 0;
public:
	CRPMPROM16(CRPMPLoader *fs)
	{
		this->fs = fs;
		load_manual_mappers();
		this->ROM = internalROM;
		memcpy(this->ROM, baseROM16k, sizeof(baseROM16k));;
		memcpy(this->ROM+0x4000, baseROM16k, sizeof(baseROM16k));;
		ROM[CMD_ADDR] = 1;
		memset(string, 0, 16);
		char *str = fs->readcfg();
		memset(directory, 0, 2048);
		if (!str || str[0] == 0) {
			strcpy(fs->str, "/");
			str = fs->str;
		}
		{
			printf("cfg=%s\n", str);
			int i = 0;
			char c = 0;
			if (*str == '.')
				str++;	
			while(*str == '/') str++;
			path[depth++] = (char*) "/";
			path[depth++] = str;
			while(c = str[i++])
			{
				if (c == '/')
				{
					str[i-1] = 0;
					if (str[i] != '/' && str[i])
					{
						path[depth] = str+i;
						// printf(" depth%d:%s\n", depth, path[depth]);
						depth++;
					}
				}
			}
			depth--;
			if (depth)
			{
				if (strlen(path[depth]) > 0)
				{
					// printf("selectedfile:%s\n", path[depth]);
					fs->setSelectfile(path[depth]);
				}
			}
			setdir();
			getromlist();
			if (romnum == 0)
			{
				depth = 0;
				strcpy(directory, "Drives:");
				roms = fs->getdrivelist();
				romnum = fs->getRomNum();
				start = cursor = 0;
			}
		}
	}
	void getromlist()
	{
		if (depth == 0)
		{
			roms = fs->getdrivelist();
			romnum = fs->getRomNum();
			return;
		}
		printf("getromlist\n");
		roms = fs->romlist(directory);
		romnum = fs->getRomNum();
		cursor = fs->getCursor();
		// romlist = true;
	}
	const char *footer = "(c) 2026 meesokim x TEAM NEO";
	const char *machine[4] = {"1", "2", "2+", "TR"};

	void drawmenu()
	{
		char *str = (char *)(ROM + 0x2000);
		char *strline;
		char msg[40];
		if (romnum > 0 && roms)
		{
			curfile = roms[cursor].filename;
		}
		else
			curfile = 0;
		int width = 40;
		int height = 24;
		int w0 = width - 5;
		int page = ((romnum-1) / LINES) + 1;
		int curpage = cursor / LINES + 1;
		memset(str, 0x20, width*height);
		char numstr[100];
		char romfile[1024];
		if (fs->is_bg_scanning())
			sprintf(numstr, " %d/%d+", curpage, page);
		else
			sprintf(numstr, " %d/%d", curpage, page);
		if (string[0] != 0)
			sprintf(str+(width>40?20:0), "\x89\x8a\x8b%s Zemmix Drive v1.2 ", machine[msxver]);
		else
			sprintf(str+(width>40?20:0), "\x89\x8a\x8b%s Zemmix Drive v1.2                ", machine[msxver]);
		strcpy(str+width-strlen(numstr), numstr);
		sprintf(str+width*1, "%s", directory);
		if (string[0])
			sprintf(str+width*2-strlen(string)-2, "[%s]", string);
		memset(str+width*2, 0x17, width);
		if (message)
			sprintf(str+width*23+((width-strlen(message))/2), "%s", message);
		else if (romnum > 0 && roms && roms[cursor].type == 'F')
		{
			int mm_id = get_manual_mapper(roms[cursor].filename);
			char fbuf[48];
			snprintf(fbuf, sizeof(fbuf), "[/]Map:%-10s [RET]Run [BS]Up/Drv",
			         mm_id >= 0 ? hw_mapper_name(mm_id) : "Auto");
			memcpy(str+width*23, fbuf, strlen(fbuf) > 40 ? 40 : strlen(fbuf));
		}
		else
			sprintf(str+width*23, "%40s", footer);
		if (cursor + 1 > romnum)
		{
			cursor = romnum - 1;
		}
		if (start + LINES < cursor || start == cursor)
		{
			start = cursor - LINES + 1;
		}
		if (start < 0)
			start = 0; 
		else if (cursor < start)
			start = cursor;
		else if (cursor - (LINES-1) >= start)
			start = cursor - (LINES-1);
		int loc = start;
		//printf("start=%d,cursor=%d\n", start, cursor);
		char sizestr[1000];
		for(int i = 0; i < LINES && (loc < romnum) && romnum > 0; i++)
		{
			int j = 0;
			strline = str+width*(i+3);
			memset(strline, ' ', width);
			strcpy(romfile, roms[loc].filename);
			int size = roms[loc].size;
			if (roms[loc].type == 'D')
				strcpy(sizestr, "<DIR>");
			else if (roms[loc].type == 'M')
				strcpy(sizestr, "<DRV>");
			else
			{
				if (size < 0)
				{
					size = fs->getFileSize(roms[loc].filename);
					roms[loc].size = size;
				}
				if (size > 1024 * 1024)
					sprintf(sizestr, "%3dM", size/(1024*1024));
				else if (size > 1023)
					sprintf(sizestr, "%3dK", size/1024);
				else
					sprintf(sizestr, "%dk", size);
			}
			int inv = (loc == cursor ? 0x70 : 0);
			int len = strlen(romfile);
			int s = (ralign && inv ? (len > w0 ? len - w0 : 0) : 0);
			len = len - s;
			memcpy(strline, &romfile[s],(len > w0 ? w0 : len));
			sprintf(strline+w0, "%5s", sizestr);
			if (inv)
				for(j=0;j<(width);j++)
					strline[j] += (strline[j] ? inv : ' ' + inv);
			loc++;
		}
		memset(str+width*22, 0x17, width);
		if (compfiles && cno > 0) {
			int line = 4 + 7 - (cno > 10 ? 10 : cno) / 2;
			strline = str+width*line+width/8+1;
			strline[0] = '\x18';
			memset(strline+1, '\x17', 25);
			strline[26] = '\x19';
			strline +=width;
			int max = cno > 10 ? 10 : cno;
			if (subcursor >= cno)
				subcursor = cno-1;
			else if (subcursor < 0)
				subcursor = 0;
			if (max == 10) {
				if (substart + max <= subcursor)
					substart = subcursor - max + 1;
				else if (substart > subcursor)
					substart = subcursor;
			}
			for(int i=0;i < max;i++)
			{
				int loc = substart + i;// + (subcursor > max) ? cno - max : 0;
				size = compfiles[loc].size;
				if (size > 1024 * 1024)
					sprintf(sizestr, "%3dM", size/(1024*1024));
				else if (size > 1023)
					sprintf(sizestr, "%3dK", size/1024);
				else
					sprintf(sizestr, "%d", size);
				sprintf(msg, "%-20s %4s", compfiles[loc].filename, sizestr);
				if (loc == subcursor)
					for(int j=0;j<25;j++)
						msg[j] += 0x70;
				sprintf(strline, "\x16%s\x15", msg);
				strline+=width;
			}
			strline[0] = '\x1a';
			memset(strline+1, '\x14', 25);
			strline[26] = '\x1b';
		}
		else if (mapper_menu) {
			static const char *labels[7] = {
				"Auto (DB / Heuristic)",
				"0: Konami SCC / SCC+",
				"1: ASCII 8KB",
				"2: Konami 4 (No SCC)",
				"3: ASCII 16KB",
				"4: Plain (Linear 64K)",
				"5: Generic 8KB"
			};
			int line = 6;
			strline = str + width * line + width / 8 + 1;
			strline[0] = '\x18';
			memset(strline + 1, '\x17', 25);
			strline[26] = '\x19';
			strline += width;
			for (int i = 0; i < 7; i++) {
				sprintf(msg, " %-24s", labels[i]);
				if (i == mapper_cursor)
					for (int j = 0; j < 25; j++)
						msg[j] += 0x70;
				sprintf(strline, "\x16%s\x15", msg);
				strline += width;
			}
			strline[0] = '\x1a';
			memset(strline + 1, '\x14', 25);
			strline[26] = '\x1b';
		}
	}
	int dialog = 0;
	void menukey(uint8_t a)
	{
		int cur = this->cursor;
		int subcur = this->subcursor;
		bool redraw = false;
		//printf("key=(%d)'%c'\n", a, a>' '?a:'.');
		if (message)
		{
			if (a == 'Y' || a == 'y')
			{
				redraw = remove();
				message = 0;
			}
			else if (a == 'N' || a == 'n' || a == MSX_KEY_ESC || a == MSX_KEY_DEL)
			{
				message = 0;
				redraw = true;
			}
			else if (a == 'S' || a == 's')
			{
				redraw = remove("av");
				message = 0;
			}
			else if (a == 'M' || a == 'm')
			{
				redraw = remove("broken");
				message = 0;
			}
		}
		else if (mapper_menu)
		{
			if (a == MSX_KEY_UP) {
				if (mapper_cursor > 0) mapper_cursor--;
				redraw = true;
			} else if (a == MSX_KEY_DOWN) {
				if (mapper_cursor < 6) mapper_cursor++;
				redraw = true;
			} else if (a == MSX_KEY_ENTER || a == ' ') {
				if (romnum > 0 && roms && roms[cursor].type == 'F') {
					set_manual_mapper(roms[cursor].filename, mapper_cursor - 1);
				}
				mapper_menu = false;
				redraw = true;
			} else if (a == MSX_KEY_ESC || a == MSX_KEY_BS || a == '/') {
				mapper_menu = false;
				redraw = true;
			}
		}
		else 
		{
			if (a == MSX_KEY_UP)
			{
				if (cno)
				{
					if (subcursor > 0)
						subcursor--;
				}
				else if (cursor > 0)
				{
					cursor--;
				}
			} 
			else if (a == MSX_KEY_DOWN)
			{
				if (cno)
				{
					if (subcursor < cno - 1)
						subcursor++;
				}
				else if (cursor < romnum - 1)
				{
					cursor++;
				}
			}
			else if (a == MSX_KEY_TAB)
			{
				ralign = !ralign;
				redraw = true;			
			}
			else if (a == MSX_KEY_LEFT)
			{
				if (cursor - LINES >= 0)
				{
					cursor -= LINES;
					start -= LINES;
				}
				else
				{
					start = 0;
					cursor = 0;
				}
			}
			else if (a == MSX_KEY_RIGHT)
			{
				if (cursor + LINES < romnum)
				{
					cursor += LINES;
					start += LINES;
				}
				else if (start + LINES < romnum)
				{
					cursor = romnum - 1;
					start += LINES;
				}
				else 
				{
					cursor = romnum - 1;
				}
			}
			else if (a == MSX_KEY_INS)
			{
				if (cursor == start)
					cursor = (cursor - LINES > 0 ? cursor - LINES : 0);
				else
					cursor = (cursor - LINES > start ? cursor - LINES : start);
			} 
			else if (a == MSX_KEY_DEL)
			{
				if (romnum > 0 && roms[cursor].type == 'F')
				{
					message = (char *)"Delete this rom file (Y/N)?";
					redraw = true;
					printf("%s\n", message);
				}
	//				redraw = remove(cursor);		
			}
			else if (a == MSX_KEY_ESC) 
			{
				cno = 0;
				redraw = true;
			}
			else if (a == MSX_KEY_ENTER || a == ' ' || a == 0x1b)
			{
				m4edisk = (a == 0x1b ? true:false);
				if (romnum > 0 && cursor < romnum)
				{
					switch (roms[cursor].type)
					{
						case 'F':
							ROM[CMD_ADDR] = 2 + (m4edisk ? 1 : 0);
							printf("CMD_ADDR:%d\n", ROM[CMD_ADDR]);
							fs->launch = false;
							execute = true;
							return;
						case 'D':
							pushdir(roms[cursor].filename);
							getromlist();
							redraw = true;
							break;
						case 'M':
							fs->setBaseDir(roms[cursor].filename);
							depth = 1;
							path[0] = (char *)"/";
							strcpy(directory, "/");
							getromlist();
							start = cursor = 0;
							string[0] = 0;
							redraw = true;
							break;
						case 'V':
							ROM[CMD_ADDR] = 4;
							printf("MV2 PLAY:%s (mode=%d)\n", roms[cursor].filename, ROM[CMD_ADDR]);
							curfile = roms[cursor].filename;
							play = true;
							mv2_active_bank = 0;
							mv2_bank_ready = false;
							mv2_need_prefetch = false;
							mv2_eof_pending = false;
							mv2_start_us = 0;
							mv2_audio_sent_samples = 0;
							mv2_perf_frames = 0;
							mv2_perf_fallback = 0;
							mv2_perf_read_us = 0;
							mv2_perf_mp3_us = 0;
							mv2_perf_spi_us = 0;
							mv2_perf_wait_us = 0;
							mv2_perf_pcm_samples = 0;
							mv2_last_tv = {0, 0};
							init_mp3();
							fs->open_mv2(curfile);
							frame = 0;
							if (zmx_has_mv2_callback()) {
								if (mv2_prepare_and_send(0)) {
									zmx_swap_mv2_bank(0);
									mv2_need_prefetch = true;
								}
							} else {
								if (fs->read_mv2(this->ROM + 0x4000)) {
									play_mp3(ROM + (0xb200 - 0x4000), 0x0e00);
								}
							}
							return;
						case 'Z':
							ROMDATA *data;
							compfiles = fs->getcompfiles(roms[cursor].filename);
							if (fs->launch) {
								ROM[CMD_ADDR] = 2 + (m4edisk ? 1 : 0);
								execute = true;
								return;
							}
							cno = fs->compfiles_no;
							subcursor = 0;
							// for(int no = 0; no < cno; no++)
							// {
							// 	data = &compfiles[no];
							// 	printf("%d.%s %d\n", no, data->filename, data->size);
							// }
							redraw = true;
							break;
						
					}
				}
			}
			else if (a == MSX_KEY_HOME)
			{
				redraw = cdup();
			}
			else if (a == '/' || a == MSX_KEY_SELECT)
			{
				if (romnum > 0 && roms && roms[cursor].type == 'F' && cno == 0) {
					int mm_id = get_manual_mapper(roms[cursor].filename);
					mapper_cursor = (mm_id >= 0 && mm_id <= 5) ? (mm_id + 1) : 0;
					mapper_menu = true;
					redraw = true;
				}
			}
			else if (a >= '1' && a <= 'z' && idx < 10)
			{
				string[idx++] = a;
				string[idx] = 0;
				ROMDATA *tmp = fs->romsearch(string);
				if (fs->getPartNum())
				{
					roms = tmp;
					cursor = 0;
					romnum = fs->getPartNum();
				}
				else
					string[--idx] = 0;	
				redraw = true;
			}
			if (a == MSX_KEY_BS)
			{
				if (cno > 0) {
					cno = 0;
					redraw = true;
				}
				else if (idx > 0)
				{
					string[--idx] = 0;
					roms = fs->romsearch(string);
					cursor = 0;
					romnum = fs->getPartNum();
					redraw = true;
				}
				else
					redraw = cdup();
			}
			else if (a == 1)
			{
				redraw = true;
			}

		}
		if (cur != this->cursor || subcur != this->subcursor || redraw)
		{
			drawmenu();
			ROM[CMD_ADDR] = 1;
		}
		else
			ROM[CMD_ADDR] = 0;
	}
	bool cdup()
	{
		bool redraw = false;
		if (depth > 1)
		{
			popdir();
			char *lastpath = path[depth];
			getromlist();
			//printf("lastpath=%s\n", lastpath);
			start = cursor = 0;
			for(int i = 0; i < romnum; i++)
				if (strcasestr(roms[i].filename, lastpath))
				{
					cursor = i;
					break;
				}
//				for(int i = 0; i < romnum; i++)
//					printf("%d.%s\n", i, roms[i].str());			
//				printf("getromlist directory=%s, rom:%d, cursor=%d\r\n", directory, romnum, cursor);
			redraw = true;
			string[0] = 0;
		}
		else if (depth == 1)
		{
			depth = 0;
			strcpy(directory, "Drives:");
			roms = fs->getdrivelist();
			romnum = fs->getRomNum();
			start = cursor = 0;
			string[0] = 0;
			redraw = true;
		}
		else
		{
			cursor = 0;
		}
		return redraw;		
	}
	bool remove(std::string target = "")
	{
		roms = fs->remove(string, cursor, target.c_str());
		if (idx > 0)
		{
			romnum = fs->getPartNum();
			if (!romnum)
			{
				while(idx > 1)
				{
					string[--idx] = 0;
					roms = fs->romsearch(string);
					cursor = 0;
					romnum = fs->getPartNum();
					if (romnum > 0)
						break;
				}
				if (!romnum)
					getromlist();
			}
		}
		else
			romnum = fs->getRomNum();
		return true;
	}
	void pushdir(char *dir)
	{
		//printf("pushdir\n");
		path[depth] = new char[strlen(dir)+1];
		strcpy(path[depth], dir);
		depth++;
		setdir();
	}
	void popdir()
	{
		if (depth > 0)
		{
			depth--;
			setdir();
		}
	}
	void setdir()
	{
		// printf("setdir: depth(%d)\n", depth);
		strcpy(directory, "");
		for(int i = 0; i < depth; i++)
		{
			strcat(directory, path[i]);
			int len = strlen(path[i]);
			if (len > 0 && path[i][len-1] != '/')
				strcat(directory, "/");
		}
		// printf("setdir directory=%s(%d)\n", directory, strlen(directory));
	}
	char *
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
	bool memRange(uint16_t addr) override
	{
		this->addr = addr;
		return (addr >= 0x4000 && addr < 0xc000);
	}	
	uint8_t getMemByte() override
	{
		int pos = addr >= 0x4000 ? addr - 0x4000 : addr;
		// pos = pos % 0x4000;
		uint8_t byte = ROM[pos];
		if (addr == 0x7fff)
		{
			if (rpmp0)
			{
				printf("[ZMX] Game %s handed over to MSX_MiSTer hardware mapper!\n", rpmp0->getFileName());
				rpmp0 = 0;
				byte = 0;
			}
		}
		return byte;
	};
	void setMemByte(uint8_t byte) override
	{
		// printf("setMemByte: addr=%04x, byte=%02x\n", addr, byte);
		if (addr == (CMD_ADDR+0x4000))
		{
			if (execute && curfile && byte == 6)
			{
				fs->writecfg(curfile);
				if (fs->launch)
					rpmp0 = fs->loadrom(m4edisk);
				else
					rpmp0 = fs->load(curfile, m4edisk);
				char *scr = (char *)(ROM + 0x2000);
				memset(scr, ' ', 40 * 24);
				if (rpmp0) {
					exec_addr = fs->getExecAddr();
					const char *mname = rpmp0->getMapperName();
					int manual_id = get_manual_mapper(rpmp0->getFileName());
					int mtype = (manual_id >= 0) ? manual_id : get_mister_mapper_type(mname);
					const char *hw_name = hw_mapper_name(mtype);
					char lbuf[64];
					snprintf(lbuf, sizeof(lbuf), "File  : %.30s", rpmp0->getFileName());
					put_scr_line(scr + 40 * 8 + 2, lbuf);
					snprintf(lbuf, sizeof(lbuf), "Size  : %d KB (Exec: %04X)", rpmp0->size / 1024, exec_addr);
					put_scr_line(scr + 40 * 10 + 2, lbuf);
					snprintf(lbuf, sizeof(lbuf), "Type  : %.30s", mname ? mname : "unknown");
					put_scr_line(scr + 40 * 11 + 2, lbuf);
					snprintf(lbuf, sizeof(lbuf), "Mapper: %s (ID %d) [%s]", hw_name, mtype, manual_id >= 0 ? "Manual" : "Auto");
					put_scr_line(scr + 40 * 12 + 2, lbuf);
					put_scr_line(scr + 40 * 13 + 2, "Mode  : Cold Reset");
				} else {
					put_scr_line(scr + 40 * 10 + 2, "ERROR: Failed to load ROM");
				}
				ROM[CMD_ADDR] = 0;
			}
			else if (byte) {
				if (play) {
					play = false;
					fs->close_mv2();
				}
				menukey(byte);
			}
			else if (execute && curfile)
			{
				if (!rpmp0) {
					fs->writecfg(curfile);
					printf("fs %p: curfile=%s, launch=%d\n", fs, curfile ? curfile : "null", fs->launch);
					if (fs->launch)
						rpmp0 = fs->loadrom(m4edisk);
					else
						rpmp0 = fs->load(curfile, m4edisk);
				}
				if (rpmp0) {
					exec_addr = fs->getExecAddr();
					ROM[0x3ffc] = exec_addr;
					ROM[0x3ffd] = exec_addr >> 8;
					printf("exec_addr:%04x, rpmp0=%p\n", exec_addr, rpmp0);

					// Deliver game ROM to MSX_MiSTer FPGA hardware mapper
					const char *mname = rpmp0->getMapperName();
					int manual_id = get_manual_mapper(rpmp0->getFileName());
					int mtype = (manual_id >= 0) ? manual_id : get_mister_mapper_type(mname);
					const char *hw_name = hw_mapper_name(mtype);
					int slot_flags = 0x80; // bit7=auto slot, cold_reset for full MSX BIOS compatibility
					printf("[ZMX] Delivering ROM to MSX_MiSTer: %s (%dKB, Mapper: %s -> %s (ID %d, %s), exec=0x%04X, cold_reset)\n",
					       rpmp0->getFileName(), rpmp0->size / 1024, mname, hw_name, mtype,
					       manual_id >= 0 ? "Manual" : "Auto", exec_addr);
					FILE *mf = fopen("/tmp/zmx_mapper.log", "w");
					if (mf) {
						fprintf(mf, "file=%s\nsize_kb=%d\nromtype=%s\nhw_mapper=%s (ID %d, %s)\nexec_addr=0x%04X\nmode=cold_reset\n",
							rpmp0->getFileName(), rpmp0->size / 1024, mname ? mname : "unknown",
							hw_name, mtype, manual_id >= 0 ? "Manual" : "Auto", exec_addr);
						fclose(mf);
					}
					zmx_transfer_rom_to_mister(rpmp0->ROM, rpmp0->size, mtype, slot_flags);
				} else {
					printf("ERROR: failed to load %s\n", curfile ? curfile : "null");
				}
				execute = false;
			}
			else if (play && curfile)
			{
				mv2_advance_frame(false);
			}
		} else if (addr == (CMD_ADDR-1+0x4000))
		{
			msxver = byte;
		} else if (addr == (CMD_ADDR-2+0x4000))
		{
			if (byte == 0xFF) {
				ROM[CMD_ADDR] = 0;
				play = false;
				mv2_bank_ready = false;
				mv2_need_prefetch = false;
				mv2_eof_pending = false;
				fs->close_mv2();
				zmx_mv2_stop_notify();
				return;
			}
			mv2_advance_frame(true);
		}
	}
	void idle() override
	{
		mv2_idle_prefetch();
		if (!play && !execute && fs && fs->is_bg_scanning() && strcmp(directory, "Drives:") != 0 && !compfiles)
		{
			char saved_name[1024] = {0};
			if (romnum > 0 && roms && cursor >= 0 && cursor < romnum)
				strncpy(saved_name, roms[cursor].filename, sizeof(saved_name) - 1);
			if (fs->step_bg_scan(100))
			{
				if (string[0])
				{
					roms = fs->romsearch(string);
					romnum = fs->getPartNum();
				}
				else
				{
					roms = fs->getRomsData();
					romnum = fs->getRomNum();
				}
				if (saved_name[0] && romnum > 0 && roms)
				{
					for (int i = 0; i < romnum; i++)
					{
						if (strcmp(roms[i].filename, saved_name) == 0)
						{
							cursor = i;
							break;
						}
					}
				}
				drawmenu();
			}
		}
	}
	void setIoByte(uint8_t port, uint8_t value)
	{
		if (port == 0 && value == 0)
			::rpmp = this;
	}
};
