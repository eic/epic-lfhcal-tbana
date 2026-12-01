#! /bin/bash

if [ $1 = "fbockTB" ]; then 
  dataDirIn=/media/fbock/ALICE2-4TB/202605_SPSH2/HGCROCData
  dataDirOut=/media/fbock/ALICE2-4TB/202605_SPSH2/HGCROCData  
fi

# Just the muons from each set
if [ $2 == "FullSetB" ]; then
  echo "Stripping FullSet B"
  runs='Muon_FullSetB_1 Muon_FullSetB_2'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_ImpR_$runNr.root -A $dataDirOut/calib_ImpR_$runNr.root
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp2R_$runNr.root -A $dataDirOut/calib_Imp2R_$runNr.root
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp3R_$runNr.root -A $dataDirOut/calib_Imp3R_$runNr.root
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done

  runNrSp='Muon_FullSetB_2'
#   ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_ImpR_3Int_$runNrSp.root -A $dataDirOut/calib_ImpR_3Int_$runNrSp.root
#   ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp2R_3Int_$runNrSp.root -A $dataDirOut/calib_Imp2R_3Int_$runNrSp.root
#   ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_ImpR_5Int_$runNrSp.root -A $dataDirOut/calib_ImpR_5Int_$runNrSp.root
#   ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp2R_5Int_$runNrSp.root -A $dataDirOut/calib_Imp2R_5Int_$runNrSp.root
  
# Just the muons from each set
elif [ $2 == "FullSetC" ]; then
  echo "Stripping FullSet C"
  runs='Muon_FullSetC_1 Muon_FullSetC_2 Muon_FullSetC_3'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done
elif [ $2 == "FullSetD" ]; then
  echo "Stripping FullSet D"
  runs='Muon_FullSetD_1 Muon_FullSetD_2'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done

elif [ $2 == "FullSetE" ]; then
  echo "Stripping FullSet E"
  runs='Muon_FullSetE_1 Muon_FullSetE_2 Muon_FullSetE_3'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done
elif [ $2 == "FullSetF" ]; then
  echo "Stripping FullSet F"
  runs='Muon_FullSetF_1 Muon_FullSetF_2'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done
elif [ $2 == "FullSetG" ]; then
  echo "Stripping FullSet G"
  runs='Muon_FullSetG_1 Muon_FullSetG_2'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp5R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done  
elif [ $2 == "HVScan" ]; then
  echo "Stripping HVScan"
  runs='194 195 196 197 198 199 200 201 202'
  for runNr in $runs; do
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_ImpR_$runNr.root -A $dataDirOut/calib_ImpR_$runNr.root
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp2R_$runNr.root -A $dataDirOut/calib_Imp2R_$runNr.root
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp3R_$runNr.root -A $dataDirOut/calib_Imp3R_$runNr.root
#     ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp7R_$runNr.root $dataDirOut/calib_Final_$runNr.root
    cp $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp7R_$runNr\_calib.txt $dataDirOut/calib_Final_$runNr\_calib.txt
  done
elif [ $2 == "ParamScan" ]; then
  echo "Stripping ParamScan"
  runs='295 298 300 302 304 306 308 310 329 331 333 335 337 339 341 343 345 347 349 351 353 355 357 359 361 363 366 369'
  for runNr in $runs; do
    ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_ImpR_$runNr.root -A $dataDirOut/calib_ImpR_$runNr.root
    ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp2R_$runNr.root -A $dataDirOut/calib_Imp2R_$runNr.root
    ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp3R_$runNr.root -A $dataDirOut/calib_Imp3R_$runNr.root
    ./DataPrep -a -i $dataDirIn/rawHGCROC_wPedwMuon_wBC_Imp4R_$runNr.root -A $dataDirOut/calib_Imp4R_$runNr.root
  done


elif [ $2 == "copyFinalToRepo" ]; then
  cp $dataDirOut/calib_Final_194.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_44V.root
  cp $dataDirOut/calib_Final_194_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_44V.txt
  cp $dataDirOut/calib_Final_195.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_43V.root
  cp $dataDirOut/calib_Final_195_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_43V.txt
  cp $dataDirOut/calib_Final_196.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_43V_5.root
  cp $dataDirOut/calib_Final_196_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_43_5V.txt
  cp $dataDirOut/calib_Final_197.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_44V_5.root
  cp $dataDirOut/calib_Final_197_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_44_5V.txt
  cp $dataDirOut/calib_Final_198.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_45V.root
  cp $dataDirOut/calib_Final_198_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_45V.txt
  cp $dataDirOut/calib_Final_199.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_45_5V.root
  cp $dataDirOut/calib_Final_199_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_45_5V.txt
  cp $dataDirOut/calib_Final_200.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_46V.root
  cp $dataDirOut/calib_Final_200_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_46V.txt
  cp $dataDirOut/calib_Final_201.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_42V.root
  cp $dataDirOut/calib_Final_201_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_42V.txt
  cp $dataDirOut/calib_Final_202.root   ../calibrations/TB2026/calib_SPS-H2_HVScan_42_5V.root
  cp $dataDirOut/calib_Final_202_calib.txt  ../calibrations/TB2026/calib_SPS-H2_HVScan_42_5V.txt
  
  runs="FullSetB_1 FullSetB_2 FullSetC_1 FullSetC_2 FullSetC_3 FullSetD_1 FullSetD_2 FullSetE_1 FullSetE_2 FullSetE_3 FullSetF_1 FullSetF_2 FullSetG_1 FullSetG_2 FullSetG_1        "
  for runNr in $runs; do
    cp $dataDirOut/calib_Final_Muon_$runNr.root  ../calibrations/TB2026/calib_SPS-H2_$runNr.root
    cp $dataDirOut/calib_Final_Muon_$runNr\_calib.txt  ../calibrations/TB2026/calib_SPS-H2_$runNr.txt
  done  
fi



