/*++

Copyright (c) Microsoft Corporation.  All rights reserved.

    THIS CODE AND INFORMATION IS PROVIDED "AS IS" WITHOUT WARRANTY OF ANY
    KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
    IMPLIED WARRANTIES OF MERCHANTABILITY AND/OR FITNESS FOR A PARTICULAR
    PURPOSE.

ModuleName:

    public.h

Abstract:

    Contains definitions used both by driver and application


--*/

#pragma once

//
// Service GUID and name for the service published by our bth server device
//

/* 74ec2172-0bad-4d01-8f77-997b2be0722a */
DEFINE_GUID(BTHECHOSAMPLE_SVC_GUID, 0x74ec2172, 0x0bad, 0x4d01, 0x8f, 0x77, 0x99, 0x7b, 0x2b, 0xe0, 0x72, 0x2a);
extern __declspec(selectany) const PWSTR BthEchoSampleSvcName = L"BthEchoSampleSrv";

//
// Device interface exposed by our bth client device
//

/* 46935d44-55bb-4da5-a8ac-317b65229011 */
DEFINE_GUID(BTHECHOSAMPLE_DEVICE_INTERFACE, 0x46935d44, 0x55bb, 0x4da5, 0xa8, 0xac, 0x31, 0x7b, 0x65, 0x22, 0x90, 0x11);

// ABI v1; mirrored in the self-contained applePodsPro.cpp.
#define IOCTL_AAP_GET_INFO CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_READ_ACCESS)
typedef struct _AAP_INFO {
    ULONGLONG Address;
    ULONG Version;
    USHORT Psm;
    USHORT InMtu;
    USHORT OutMtu;
    USHORT Reserved;
    ULONG Connected;
} AAP_INFO;
C_ASSERT(sizeof(AAP_INFO) == 24);
