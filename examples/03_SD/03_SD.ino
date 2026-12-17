// 03 microSD: mount the card, show its size, write a file, read it back, count files
// Trigger: runs on boot - results are logged line by line, like a terminal
// Needs: FAT32 microSD inserted
#include <SunFounder_NanoESP32_Extension.h>
#include <dirent.h>                          // opendir / readdir, to count files

SNE_Ext ext;                                 // one object owns display / camera / SD

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                      // serial monitor, optional here
  delay(300);  // 300 ms settle time only - nothing waits for USB; lines printed before a monitor is open are lost

  ext.display.begin();                       // turn the panel on and clear it to black

  // Mount the card. Uncomment a different setting if you need one:
  bool ok = ext.sd.begin();                  // default: 10 MHz clock, 4 open files, never formats
  // SNE_SD::Config cfg;                     // or build a custom config:
  // cfg.maxFreqKhz = 20000;                 //   20 MHz - faster, still stable on this board
  // cfg.formatOnFail = true;                //   format the card if the filesystem is broken
  // ok = ext.sd.begin(cfg);                 //   and mount with it
  // ext.sd.remount();                       //   call this after swapping the card

  // logf() = terminal-style: each call adds one line below the previous one.
  ext.display.logf("mount=%d  %u MB", (int)ok, (unsigned)ext.sd.sizeMB());   // 1 = ready

  if (!ok) {                                 // no card or mount failed
    ext.display.logLine("check card", ST77XX_RED);   // red line
    return;                                  // nothing else to do
  }

  // Write a text file: "wb" = overwrite if it already exists
  FILE *w = ext.sd.open("/sdcard/hello.txt", "wb");   // open the file for writing (create or overwrite)
  bool wok = false;                          // did the write succeed?
  if (w) { wok = (fprintf(w, "Hello SunFounder SD") > 0); ext.sd.close(w); }   // write the text, then close the file
  ext.display.logf("write=%d", (int)wok);   // 1 = written

  // Read it back into a buffer, then show its first characters
  char buf[40] = {0};                        // zeroed, so it is safe to print
  FILE *r = ext.sd.open("/sdcard/hello.txt", "rb");   // open the same file for reading
  if (r) { fread(buf, 1, sizeof(buf) - 1, r); ext.sd.close(r); }   // read up to 39 bytes, then close
  ext.display.logf("read=%.14s", buf[0] ? buf : "-");   // show the first 14 characters

  // Count the files in the root folder (hidden entries starting with '.' are skipped)
  int files = 0;   // file counter
  DIR *dir = opendir("/sdcard");   // open the card's root folder
  if (dir) {   // opened?
    struct dirent *e;   // one folder entry
    while ((e = readdir(dir))) { if (e->d_name[0] != '.') files++; }   // skip names that start with '.' and count the rest
    closedir(dir);   // done with the folder
  }
  ext.display.logf("files=%d", files);   // show the count
}

// ---- Other SD functions, with their parameters ----
// ext.sd.mounted();                          true while a card is mounted (same as ready())
// ext.sd.lastError();                        raw esp_err_t of the last failed mount (0 = ok)
// ext.sd.remount();                          re-read the card after swapping it (~70 ms)
// ext.sd.end();                              unmount; safe to call when nothing is mounted
// ext.sd.config().maxFiles;                  the settings begin() used
// ext.sd.formatOnFail(true);                 opt in: format the card when the filesystem is broken (destructive!)
// ext.sd.sizeMB();                           card capacity in MB (0 when not mounted)

void loop() {   // runs forever; the toasts clear themselves
  delay(1000);                               // log stays on screen, nothing to do here
}