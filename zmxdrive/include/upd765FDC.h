//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// upd765 FDC - UPD Floppy Disk Controller
//-----------------------------------------------------------------------------------------------
//#define printf(fmt, ...) (0)

#define UPD765_KEEP    0x00
#define UPD765_INIT    0x01
#define UPD765_EJECT   0x02
#define UPD765_A       0x00
#define UPD765_B       0x10

#define UPD765_STATUS  0
#define UPD765_DATA    1
#define UPD765_COMMAND 1

#define F_FDD0_BUSY  0x01
#define F_FDD1_BUSY  0x02
#define F_FDD2_BUSY  0x04
#define F_FDD3_BUSY  0x08
#define F_FDC_BUSY   0x10
#define F_EXECMODE   0x20
#define F_DATAOUT    0x40
#define F_DATAMSTR   0x80

                             /* STATUS register at IRQ:        */
#define F0_DRIVE     0x03    /* Current disk drive number      */
#define F0_SIDE      0x04    /* Current side number            */
#define F0_NOTREADY  0x08    /* Disk drive not ready           */
#define F0_FDDFAULT  0x10    /* Disk drive failed              */
#define F0_SEEKEND   0x20    /* SEEK operation finished        */
#define F0_RESULT    0xC0    /* Command execution result:      */
#define F0_SUCCESS   0x00    /* Command completed successfully */
#define F0_FAILURE   0x40    /* Command execution failed       */
#define F0_BADCMD    0x80    /* Bad command issued             */
#define F0_WSNREADY  0xC0    /* Disk drive was not ready       */

#define F1_NOADDR    0x01    /* Address mark not found         */
#define F1_READONLY  0x02    /* The disk is write-protected    */
#define F1_NOSECTOR  0x04    /* Sector not found or deleted    */
#define F1_OVERRRUN  0x10    /* DRQ hasn't been handled        */
#define F1_BADCRC    0x20    /* Sector ID or data CRC wrong    */
#define F1_ENDTRACK  0x80    /* End of the track reached       */

#define F3_DRIVE     0x03
#define F3_SIDE      0x04
#define F3_TWOSIDES  0x08
#define F3_TRACK0    0x10
#define F3_READY     0x20
#define F3_READONLY  0x40
#define F3_FAULT     0x80

typedef unsigned char byte;

class upd765FDC {
	byte R[2];         /* Registers (0=status, 1=data)         */
	byte Cmd[16];      /* Command is being read here           */
	byte ST[4];        /* Status registers                     */
	byte PCN;          /* Current track number after SEEK      */
	byte *Ptr;         /* Data pointer when reading/writing    */
	int DWLength;      /* Data left to write or 0 if idle      */
	int DRLength;      /* Data left to read or 0 if idle       */
	int CWLength;      /* Command bytes left to write or 0     */
	int CRLength;      /* Status bytes left to read or 0       */
	FloppyDisk *Disk[4];  /* Floppy disk images for each drive    */
//	int Track[4];      /* Current track for each drive         */
//	int Side[4];       /* Current side for each drive          */
	byte Model;        /* 0: uPD765A, otherwise uPD765B        */
	byte IRQ;          /* 1: IRQ is pending                    */

	byte Verbose;      /* 1: Print debugging messages          */
public:
	upd765FDC(FloppyDisk *fd)
	{
		Disk[0] = fd;
		Disk[1] = fd;
		Disk[2] = fd;
		Disk[3] = fd;
	}
	void reset(byte Eject)
	{
		int J;

		/* Reset controller state */
		R[0]     = 0x00;
		R[1]     = 0x00;
		ST[0]    = 0x00;
		ST[1]    = 0x00;
		ST[2]    = 0x00;
		ST[3]    = 0x00;
		DRLength = 0;
		DWLength = 0;
		CRLength = 0;
		CWLength = 0;
		Model    = Eject&UPD765_B;
		IRQ      = 0;
		Eject      &= 3;

		/* For all drives... */
		for(J=0;J<4;++J)
		{
			/* Reset drive-dependent state */
			//Disk[J]  = Disks? &Disks[J]:0;
			Disk[J]->reset();
			/* Initialize disk structure, if requested */
			//if((Eject==UPD765_INIT)&&Disk[J])  InitFDI(Disk[J]);
			/* Eject disk image, if requested */
			//if((Eject==UPD765_EJECT)&&Disk[J]) EjectFDI(Disk[J]);
		}		
	}
	byte read(byte A)
	{
		int Drive;

		switch(A)
		{
			case UPD765_STATUS: /* STATUS register */
			//       printf("uPD765: Read STATUS register\n");
				/* Reset pending IRQ */
				IRQ=0;
				/* Read status */
				return(
				 (DRLength||DWLength? F_EXECMODE:0)
				| (DRLength||CRLength? F_DATAOUT:0)
				| F_DATAMSTR
				);
			case UPD765_DATA: /* DATA register */
			//       printf("uPD765: Read DATA register\n");
				/* If there is data to read... */
				if(DRLength)
				{
					/* Read data */
					A=Disk[Drive]->read();
					/* If data has been fully read... */
					if(!--DRLength)
					{
						if(Verbose) printf("uPD765: DONE reading data\n");
						/* At the end of data read, return status */
						Drive       = Cmd[1]&0x03;
						Cmd[6]   = ST[0] = Cmd[1]&0x07;
						Cmd[5]   = ST[1] = 0x00;
						Cmd[4]   = ST[2] = 0x00;
						Cmd[3]   = Disk[Drive]->header[0];
						Cmd[2]   = Disk[Drive]->header[1];
						Cmd[1]   = Disk[Drive]->header[2];
						Cmd[0]   = Disk[Drive]->header[3];
						CRLength = 7;
					}
					/* Generate an IRQ */
					IRQ=1;
					/* Return read data */
					return(A);
				}

				/* If there is status to read... */
				if(CRLength)
				{
					/* Generate an IRQ */
					IRQ=1;
					return(Cmd[--CRLength]);
				}

				/* Return default value */
				return(0x00);
		}

		/* Wrong register address */
		return(0xFF);		
	}
	byte write(byte A, byte V)
	{
		int Drive;

		switch(A)
		{
		 case UPD765_COMMAND: /* COMMAND register */
		//       printf("uPD765: Write 0x%02X to COMMAND register\n",V);
		   /* If reading data/command from the controller, ignore writes */
		   if(DRLength||CRLength) break;

		   /* If expecting data... */
		   if(DWLength)
		   {
			 /* Write data */
			 //*Ptr++=V;
			 Disk[Drive]->write(V);
			 /* If data has been fully written... */
			 if(!--DWLength)
			 {
			   if(Verbose) printf("uPD765: DONE writing data\n");
			   /* At the end of data read, return status */
			   Drive       = Cmd[1]&0x03;
			   Cmd[6]   = ST[0] = Cmd[1]&0x07;
			   Cmd[5]   = ST[1] = 0x00;
			   Cmd[4]   = ST[2] = 0x00;
			   Cmd[3]   = Disk[Drive]->header[0];
			   Cmd[2]   = Disk[Drive]->header[1];
			   Cmd[1]   = Disk[Drive]->header[2];
			   Cmd[0]   = Disk[Drive]->header[3];
			   CRLength = 7;
			 }
			 /* Generate an IRQ */
			 IRQ=1;
			 break;
		   }

		   /* If reading command parameters... */
		   if(CWLength)
		   {
			 /* Continue accepting command parameters */
			 //*Ptr++=V;
			 Disk[Drive]->write(V);
			 /* If command has been fully written, execute it */
			 if(!--CWLength) exec(Cmd);
			 /* Generate an IRQ */
			 IRQ=1;
			 break;
		   }

		   /* Expecting a new command */
		   Ptr=Cmd+1;
		   switch(Cmd[0]=V)
		   {
			 case 0x03: /* SPECIFY */
			 case 0x0F: /* SEEK */
			   /* Two more bytes needed */
			   CWLength=2;
			   break;
			 case 0x04:
			 case 0x0C: /* DRIVE-STATUS */
			 case 0x07: /* RECALIBRATE */
			 case 0x0A:
			 case 0x4A: /* READ-ID */
			   /* One more byte needed */
			   CWLength=1;
			   break;
			 case 0x08: /* IRQ-STATUS */
			 default:   /* INVALID */
			 case 0x10: case 0x30: case 0x50: case 0x70:
			 case 0x90: case 0xB0: case 0xD0: case 0xF0:
			   /* VERSION */
			   exec(Cmd);
			   break;

			 case 0x06: case 0x26: case 0x46: case 0x66:
			 case 0x86: case 0xA6: case 0xC6: case 0xE6:
			   /* READ-DATA */
			 case 0x4C: case 0x8C: case 0xCC:
			   /* READ-DELETED-DATA */
			 case 0x05: case 0x45: case 0x85: case 0xC5:
			   /* WRITE-DATA */
			 case 0x09: case 0x49: case 0x89: case 0xC9:
			   /* WRITE-DELETED-DATA */
			 case 0x02: case 0x22: case 0x42: case 0x62:
			   /* READ-DIAG */
			   /* These commands require 8 more bytes */
			   CWLength=8;
			   break;
		   }

		   /* Done */
		   break;
		}

		/* Done */
		return(1);		
	}
	void exec(byte cmd[])
	{
		int Drive,Head,J;

		/* Generate an IRQ */
		IRQ=1;

		switch(Cmd[0])
		{
		case 0x06: case 0x26: case 0x46: case 0x66:
		case 0x86: case 0xA6: case 0xC6: case 0xE6:
		  /* READ-DATA */
		case 0x4C: case 0x8C: case 0xCC:
		  /* READ-DELETED-DATA */
		  /* Arguments: CMD,DISK,TRACK,HEAD,SECTOR,LENGTH,EOT,GQL,DTL */
		  Drive = Cmd[1]&0x03;
		  J     = 0x80<<Cmd[5];
		  /* Seek to requested sector */
//		  Ptr=SeekFDI(Disk[Drive],Cmd[3],Track[Drive],Cmd[3],Cmd[2],Cmd[4]);
		  Ptr=Disk[Drive]->seek(Cmd[3],Cmd[4]);
		  if(Verbose) printf("uPD765: READ-%sDATA %d bytes from %c:%d:%d:%d ==> %s\n",Cmd[0]&0x08? "DELETED-":"",J,Drive+'A',Cmd[3],Cmd[2],Cmd[4],Ptr? "OK":"FAILED");
		  /* If seek failed... */
		  if(!Ptr)
		  {
			Cmd[6]   = ST[0] =
			  (Cmd[1]&0x07)
			| (Disk[Drive]? 0:F0_NOTREADY)
			| F0_FAILURE;
			Cmd[5]   = ST[1] =
			  (Disk[Drive]? F1_NOSECTOR:0);
			Cmd[4]   = ST[2] = 0x00;
			Cmd[3]   = 0x00;
			Cmd[2]   = 0x00;
			Cmd[1]   = 0x00;
			Cmd[0]   = 0x00;
			CRLength = 7;
		  }
		  /* Do normal read */
		  else
		  {
			/* Amount of data to be read from the sector */
			DRLength = J;
			/* No status bytes yet */
			CRLength = 0;
		  }
		  break;

		case 0x05: case 0x45: case 0x85: case 0xC5:
		  /* WRITE-DATA */
		case 0x09: case 0x49: case 0x89: case 0xC9:
		  /* WRITE-DELETED-DATA */
		  /* Arguments: CMD,DISK,TRACK,HEAD,SECTOR,LENGTH,EOT,GQL,DTL */
		  Drive = Cmd[1]&0x03;
		  J     = 0x80<<Cmd[5];
		  /* Seek to requested sector */
		  Ptr=Disk[Drive]->seek(Cmd[3],Cmd[4]);
		  if(Verbose) printf("uPD765: WRITE-%sDATA %d bytes to %c:%d:%d:%d ==> %s\n",Cmd[0]&0x08? "DELETED-":"",J,Drive+'A',Cmd[3],Cmd[2],Cmd[4],Ptr? "OK":"FAILED");
		  /* If seek failed... */
		  if(!Ptr)
		  {
			Cmd[6]   = ST[0] =
			  (Cmd[1]&0x07)
			| (Disk[Drive]? 0:F0_NOTREADY)
			| F0_FAILURE;
			Cmd[5]   = ST[1] =
			  (Disk[Drive]? F1_NOSECTOR:0);
			Cmd[4]   = ST[2] = 0x00;
			Cmd[3]   = 0x00;
			Cmd[2]   = 0x00;
			Cmd[1]   = 0x00;
			Cmd[0]   = 0x00;
			CRLength = 7;
		  }
		  /* Do normal write */
		  else
		  {
			/* Amount of data to be written to the sector */
			DWLength=J;
			/* No status bytes yet */
			CRLength=0;
		  }
		  break;

		case 0x02: case 0x22: case 0x42: case 0x62:
		  /* READ-DIAG */
		  /* Arguments: CMD,DISK,TRACK,HEAD,SECTOR,LENGTH,EOT,GQL,DTL */
		  Drive = Cmd[1]&0x03;
		  J     = 0x80<<Cmd[5];
		  /* Seek to requested sector */
//		  Ptr=SeekFDI(Disk[Drive],Cmd[3],Track[Drive],Cmd[3],Cmd[2],Cmd[4]);
		  Ptr=Disk[Drive]->seek(Cmd[3],Cmd[4]);
		  if(Verbose) printf("uPD765: READ-DIAG %d bytes from %c:%d:%d:%d ==> %s\n",J,Drive+'A',Cmd[3],Cmd[2],Cmd[4],Ptr? "OK":"FAILED");
		  /* If seek failed... */
		  if(!Ptr)
		  {
			Cmd[6]   = ST[0] =
			  (Cmd[1]&0x07)
			| (Disk[Drive]? 0:F0_NOTREADY)
			| F0_FAILURE;
			Cmd[5]   = ST[1] =
			  (Disk[Drive]? F1_NOSECTOR:0);
			Cmd[4]   = ST[2] = 0x00;
			Cmd[3]   = 0x00;
			Cmd[2]   = 0x00;
			Cmd[1]   = 0x00;
			Cmd[0]   = 0x00;
			CRLength = 7;
		  }
		  /* Do normal read */
		  else
		  {
			/* Amount of data to be read from the sector */
			DRLength = J;
			/* No status bytes yet */
			CRLength = 0;
		  }
		  break;

		case 0x03: /* SPECIFY */
		  if(Verbose) printf("uPD765: SPECIFY\n");
		  /* We can ignore this command */
		  CRLength = 0;
		  break;

		case 0x04:
		case 0x0C: /* DRIVE-STATUS */
		  Drive = Cmd[1]&0x03;
		  Head  = (Cmd[1]&0x04)>>2;
		  if(Verbose) printf("uPD765: DRIVE-STATUS drive %c:%d\n",Drive+'A',Head);
		  /* Return ST3 */
		  CRLength = 1;
		  Cmd[0]   = ST[3] =
			(Cmd[0]&0x07)
		  | (Disk[Drive]->getTrack()? F3_TRACK0:0)
		  | (Disk[Drive]?  F3_READY:0)
		  | (Disk[Drive]&&(Disk[Drive]->ss_r()>1)? F3_TWOSIDES:0);
		  break;

		case 0x07:
		case 0x17: /* RECALIBRATE */
		  Drive = Cmd[1]&0x03;
		  if(Verbose) printf("uPD765: RECALIBRATE drive %c:\n",Drive+'A');
		  /* Head goes to track #0 */
		  Disk[Drive]->setTrack(0);
		  CRLength     = 0;
		  /* Set status at the end of RECALIBRATE */
		  ST[0] = Drive|F0_SEEKEND;
		  break;

		case 0x0F: /* SEEK */
		  Drive = Cmd[1]&0x03;
		  Head  = (Cmd[1]&0x04)>>1;
		  J     = Disk[Drive]&&(Cmd[2]<Disk[Drive]->getTrack());
		  if(Verbose) printf("uPD765: SEEK drive %c:%d to track %d ==> %s\n",Drive+'A',Head,Cmd[2],J? "OK":"FAILED");
		  /* If track exists... */
		  if(J)
		  {
			/* Head goes to a given track */
			Disk[Drive]->setTrack(Cmd[2]);
			Disk[Drive]->ss_w(Head);
			CRLength     = 0;
		  }
		  /* Set status at the end of SEEK */
		  ST[0] = (Cmd[1]&0x07)|F0_SEEKEND;
		  break;

		case 0x10: case 0x30: case 0x50: case 0x70:
		case 0x90: case 0xB0: case 0xD0: case 0xF0:
		  /* VERSION */
		  if(Verbose) printf("uPD765: VERSION\n");
		  Cmd[0]   = Model|0x80;
		  CRLength = 1;
		  break;

		case 0x08: /* IRQ-STATUS */
		  if(Verbose) printf("uPD765: IRQ-STATUS\n");
		  if(ST[0]&F0_SEEKEND)
		  {
			/* Return ST0 and the last SEEKed track */
			CRLength = 2;
			Cmd[1]   = ST[0];
			Cmd[0]   = Disk[ST[0]&0x03]->getTrack();
			ST[0]    = (ST[0]&~(F0_RESULT|F0_SEEKEND))|F0_BADCMD;
		  }
		  else
		  {
			/* Treat as invalid command if no IRQ */
			CRLength = 1;
			Cmd[0]   = F0_BADCMD;
		  }
		  break;

		case 0x0A:
		case 0x4A: /* READ-ID */
		  Drive = Cmd[1]&0x03;
		  Head  = (Cmd[1]&0x04)>>1;
		  /* Seek to the first sector */
		  for(J=0;J<256;++J)
//			if(SeekFDI(Disk[Drive],Head,Track[Drive],Head,Track[Drive],J)) break;
			if(Disk[Drive]->seek(Head,J)) break;
		  if(Verbose) printf("uPD765: READ-ID drive %c:%d ==> %s\n",Drive+'A',Head,J<256? "OK":"FAILED");
		  /* If seek failed... */
		  if(J>=256)
		  {
		  }
		  else
		  {
			/* Return first sector IDs */
			Cmd[6]   = ST[0] = 0x00;
			Cmd[5]   = ST[1] = 0x00;
			Cmd[4]   = ST[2] = 0x00;
			Cmd[3]   = Disk[Drive]->header[0];
			Cmd[2]   = Disk[Drive]->header[1];
			Cmd[1]   = Disk[Drive]->header[2];
			Cmd[0]   = Disk[Drive]->header[3];
			CRLength = 7;
		  }
		  break;

		default: /* INVALID */
		  if(Verbose) printf("uPD765: Unknown command 0x%02X\n",Cmd[0]);
		  Cmd[0]   = F0_BADCMD;
		  CRLength = 1;
		  break;
		}

	}
};