#include <Arduino.h>

#include <USB.h>
#include <USBMSC.h>
#include <FirmwareMSC.h>
#include <esp_partition.h>
#include <esp_vfs_fat.h>
#include <wear_levelling.h>
#include <diskio_impl.h>


#define BLOCK_SIZE 512
#define BLOCK_COUNT 300
#define DEV_SIZE (BLOCK_COUNT * BLOCK_SIZE)
#define DEBUG 0

USBMSC MSC;

char *MEM;
char *FS;

#define MBR_PARTITION_OFFSET 0
#define MBR_LENGTH 512
char MBR_RECORD[] = 
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x52\x97\x81\xc2\x00\x00\x00\x00"
  "\x02\x00\x83\x03\x0b\x00\x01\x00\x00\x00\xc7\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
  "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x55\xaa";

FATFS* fatfs;
esp_vfs_fat_conf_t fsconfig = {
  .base_path = "/",
  .fat_drive = "0:",
  .max_files = 10
};
MKFS_PARM fsparam = {
  .fmt = FM_FAT32,
  .n_fat = 1,
  .align = 0,
  .n_root = 0,
  .au_size = 0
};

DSTATUS ramdisk_init (unsigned char pdrv);
DSTATUS ramdisk_status (unsigned char pdrv);
DRESULT ramdisk_read (unsigned char pdrv, unsigned char* buff, uint32_t sector, unsigned count);
DRESULT ramdisk_write (unsigned char pdrv, const unsigned char* buff, uint32_t sector, unsigned count);
DRESULT ramdisk_ioctl (unsigned char pdrv, unsigned char cmd, void* buff);

const ff_diskio_impl_t* ramdisk_impl = new ff_diskio_impl_t{
  ramdisk_init,
  ramdisk_status,
  ramdisk_read,
  ramdisk_write,
  ramdisk_ioctl
};


void clear_MEM(char* MEM, uint32_t offset, uint32_t count) {
  memset(MEM + offset, 0, count);
}


void write_MBR(char* MEM) {
  memcpy(MEM + MBR_PARTITION_OFFSET, MBR_RECORD, MBR_LENGTH);
}


static int32_t onWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize) {
  return bufsize;
}


static int32_t onRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize) {
  Serial.printf("READ: lba=%i offset=%i blocksize=%i\n", lba, offset, bufsize);

  #if DEBUG
  char* debug = (char*) malloc(bufsize);
  memcpy(debug, MEM + (lba*BLOCK_SIZE + offset), bufsize);
  for (int i = 0; i < bufsize; i += 8) {
    Serial.printf("%02X %02X %02X %02X %02X %02X %02X %02X", debug[i], debug[i+1], debug[i+2], debug[i+3], debug[i+4], debug[i+5], debug[i+6], debug[i+7]);

    if (i % 16 != 0) {
      Serial.print("    ");
    } else {
      Serial.println("");
    }
  }
  #endif

  memcpy(buffer, MEM + (lba*BLOCK_SIZE + offset), bufsize);
  return bufsize;
}


static bool onStartStop(uint8_t power_condition, bool start, bool load_eject) {
  return true;
}


DSTATUS ramdisk_init (unsigned char pdrv) {
  if (pdrv == 0) {return 0;}
  else {return STA_NOINIT;}
};


DSTATUS ramdisk_status (unsigned char pdrv) {
  if (pdrv == 0) {return 0;}
  else {return STA_NOINIT;}
};


DRESULT ramdisk_read (unsigned char pdrv, unsigned char* buff, uint32_t sector, unsigned count) {
  if (pdrv != 0) {return RES_PARERR;}

  memcpy(buff, FS + (sector * BLOCK_SIZE), (count * BLOCK_SIZE));
  return RES_OK;
};


DRESULT ramdisk_write (unsigned char pdrv, const unsigned char* buff, uint32_t sector, unsigned count) {
  if (pdrv != 0) {return RES_PARERR;}

  memcpy(FS + (sector * BLOCK_SIZE), buff, (count * BLOCK_SIZE));
  return RES_OK;
};
DRESULT ramdisk_ioctl (unsigned char pdrv, unsigned char cmd, void* buff) {
  if (pdrv !=0) {return RES_PARERR;}

  switch (cmd) {
    case CTRL_SYNC:
      return RES_OK;

    case GET_SECTOR_COUNT:
      *((unsigned long*) buff) = BLOCK_COUNT;
      return RES_OK;

    case GET_SECTOR_SIZE:
      *((WORD*) buff) = BLOCK_SIZE;
      return RES_OK;
    
    case GET_BLOCK_SIZE:
      *((uint32_t*) buff) = 1;
      return RES_OK;
  }

  return RES_PARERR;
};


void setup() {
  delay(1000);
  Serial.begin(BAUD_RATE);
  Serial.println("Setup initialized ...");

  Serial.printf("Allocate Memory (%i Bytes)\n", DEV_SIZE);
  MEM = (char*) malloc(DEV_SIZE);
  FS = MEM + MBR_LENGTH;
  Serial.printf("Mem at: %x\n", MEM);

  Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());

  clear_MEM(MEM, 0, DEV_SIZE);
  write_MBR(MEM);
  
  esp_vfs_fat_register_cfg(&fsconfig, &fatfs);
  
  ff_diskio_register(0, ramdisk_impl);

  
  void* work;
  UINT work_len;
  if (ESP.getFreeHeap() > 0x4000) {
    work_len = 0x4000;
  } else {
    work_len = 512;
  }
  
  work = malloc(work_len);

  
  
  
  MSC.vendorID("ESP32");
  MSC.productID("USB_MSC");
  MSC.productRevision("1.0");
  
  MSC.onRead(onRead);
  MSC.onWrite(onWrite);
  
  MSC.onStartStop(onStartStop);
  MSC.mediaPresent(true);
  MSC.begin(BLOCK_COUNT, BLOCK_SIZE);
  
  USB.begin();
  
  Serial.read();
  Serial.println("Waiting for user input ...");
  while (Serial.available() == 0) {}

  f_mkfs("0", &fsparam, work, work_len);      // why does this not create a new fs?

  Serial.println("Setup phase completed");
}

void loop() {
    delay(1000);
}
