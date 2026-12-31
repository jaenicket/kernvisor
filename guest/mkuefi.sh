#!/bin/bash
# Baut die UEFI-Firmware der VMs aus den vorbereiteten EDK-II-Quellen. Aufruf: mkuefi.sh <Quellordner>
cd "$1" || exit 1
export WORKSPACE=$PWD PYTHON3_ENABLE=TRUE PYTHON_COMMAND=python3 SOURCE_DATE_EPOCH=1704067200
make -C BaseTools -j"$(nproc)" ARCH=X64 >werkzeuge.log 2>&1 || { tail -n 30 werkzeuge.log; exit 1; }
. ./edksetup.sh BaseTools >/dev/null
build -a X64 -t GCC5 -p OvmfPkg/OvmfPkgX64.dsc -DTPM2_ENABLE=TRUE -DFD_SIZE_4MB -DBUILD_SHELL=FALSE -DSECURE_BOOT_ENABLE=TRUE -DSMM_REQUIRE=FALSE -DCC_MEASUREMENT_ENABLE=TRUE -DNETWORK_IP6_ENABLE=TRUE -b RELEASE -n "$(nproc)" --pcd PcdFirmwareVendor=L"KernVisor\\0" --pcd PcdFirmwareVersionString=L"0.27\\0" >firmware.log 2>&1 || { tail -n 30 firmware.log; exit 1; }
