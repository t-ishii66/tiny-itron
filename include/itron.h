/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* itron.h -- uITRON 4.0 types, constants, function codes and API          */
/*                                                                          */
/* Shared by the kernel and the user tasks.  Names and values follow the   */
/* uITRON 4.0 specification; only the parts this kernel implements are     */
/* defined.                                                                */

#ifndef _ITRON_H
#define _ITRON_H

/* === Data types ========================================================= */

typedef signed char	B;		/* signed 8 bit */
typedef short		H;		/* signed 16 bit */
typedef long		W;		/* signed 32 bit */
typedef unsigned char	UB;		/* unsigned 8 bit */
typedef unsigned short	UH;		/* unsigned 16 bit */
typedef unsigned long	UW;		/* unsigned 32 bit */

typedef void		*VP;		/* pointer to an unknown type */
typedef void		(*FP)();	/* program start address */
typedef int		INT;		/* natural-size signed integer */
typedef unsigned int	UINT;		/* natural-size unsigned integer */
typedef INT		BOOL;
typedef INT		FN;		/* function code */
typedef INT		ER;		/* error code */
typedef INT		ID;		/* object ID */
typedef UINT		ATR;		/* object attribute */
typedef UINT		STAT;		/* object state */
typedef INT		PRI;		/* priority */
typedef UINT		SIZE;		/* memory size */
typedef INT		TMO;		/* timeout (ticks), TMO_FEVR = -1 */
typedef UINT		RELTIM;		/* relative time (ticks) */
typedef INT		VP_INT;		/* pointer or integer */
typedef INT		ER_UINT;	/* error code or unsigned integer */

#define NULL		0
#define TRUE		1
#define FALSE		0

/* === Error codes ======================================================== */

#define E_OK		0		/* success */
#define E_NOSPT		(-9)		/* unsupported function */
#define E_TMOUT		(-50)		/* polling failed or timeout */

/* === Function codes ===================================================== */
/* A user task puts one of these in EAX before int $0x99; the kernel's     */
/* syscall_dispatch() (kernel/syscall.c) selects the service with it.      */
/* uITRON 4.0 assigns negative codes to the standard services and leaves   */
/* the rest to the implementation; -0xe3 and below are this kernel's own   */
/* extended services (the same values as v0.0.1).                          */

#define TFN_EXD_VGA_WRITE	(-0xe3)	/* print_at */
#define TFN_EXD_VGA_DEC		(-0xe4)	/* print_dec_at */

#endif
