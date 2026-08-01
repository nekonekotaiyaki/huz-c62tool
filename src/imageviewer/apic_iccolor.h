//--------------------------------------------------------------------------------------------------
// File		: apic_iccolor.h
// Desc		: aurora picture ICカラー クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__APIC_ICCOLOR_H__
#define	__APIC_ICCOLOR_H__

#include "common.h"
#include "compute/compute.h"

// カラーモード 
#define	APIC_CMODE_I6C3		(0)
#define	APIC_CMODE_I5C4		(1)
#define	APIC_CMODE_I4C5		(2)
#define	APIC_CMODE_I3C6		(3)
#define	APIC_CMODE_INDEX	(4)

namespace APIC {

class ICColor : public Compute {
public:
	ICColor();
	virtual ~ICColor();
	virtual s32 init() override;
	virtual s32 shutdown() override;
	s32 exec();

};

}	// APIC

#endif	// __APIC_ICCOLOR_H__

