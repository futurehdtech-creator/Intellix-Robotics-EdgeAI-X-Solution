Test steps:

1. Get `material` folder from [https://amba.egnyte.com/fl/pnAckpTfWI#folder-link/cnngen-public/testbins/material] with password `Amba_2023`.

2. Copy the `material` folder to the board, and create an output folder.
    e.g.
      SD card: /sdcard/mmcblk1/api_test/material
      SD card: /sdcard/mmcblk1/api_test/material/cv22_cv25
      SD card: /sdcard/mmcblk1/api_test/out

3. Reboot and launch the command to start the test for all cases.
   Please do a power-down reboot before launching the command.
   Some cases need manual confirmation. Please read the prompt messages to judge and type in letter 'y' or 'n' as "yes" or "no" confirmation.
    e.g. CV22
      board # script log.txt
      board # test_api_eazyai_core_all.sh -i /sdcard/mmcblk1/api_test/material -o /sdcard/mmcblk1/api_test/out -a /sdcard/mmcblk1/api_test/material/cv22_cv25
      board # exit
    e.g. CV5
      board # script log.txt
      board # test_api_eazyai_core_all.sh -i /sdcard/mmcblk1/api_test/material -o /sdcard/mmcblk1/api_test/out -a /sdcard/mmcblk1/api_test/material/cv5x
      board # exit

4. Check the test report files saved in the output folder, and the shell log in log.txt under the current directory.
    e.g. /sdcard/mmcblk1/api_test/out
      report_p00.txt report_p01.txt report_p02.txt report_p03.txt report_p04.txt report_p05.txt report_p06.txt ...
