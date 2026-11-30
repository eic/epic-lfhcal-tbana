#include "Analyses.h"
#include <array>
#include <vector>
#include "TROOT.h"
#include <bitset>
#ifdef __APPLE__
#include <unistd.h>
#endif
#include "TF1.h"
#include "TFitResult.h"
#include "TFitResultPtr.h"
#include "TKey.h"
#include "TH1D.h"
#include "TH2D.h"
#include "TProfile.h"
#include "TChain.h"
#include "CommonHelperFunctions.h"
#include "TileSpectra.h"
#include "CalibSummary.h"
#include "PlotHelper.h"
#include "MultiCanvas.h"
#include "TRandom3.h"
#include "TMath.h"
#include "Math/Minimizer.h"
#include "Math/MinimizerOptions.h"

#include "HGCROC_Convert.h"

#include "waveform_fitting/waveform_fit_base.h"
#include "waveform_fitting/crystal_ball_fit.h"
#include "waveform_fitting/max_sample_fit.h"
#include "waveform_fitting/max_sample_fit_n_integ.h"

// ****************************************************************************
// Checking and opening input and output files
// ****************************************************************************
bool Analyses::CheckAndOpenIO(void){
  int matchingbranch;
  if(!ASCIIinputName.IsNull()){
    std::cout << "Input to be converted into correct format :" <<  ASCIIinputName.Data() << std::endl;
    ASCIIinput.open(ASCIIinputName.Data(),std::ios::in);
    if(!ASCIIinput.is_open()){
      std::cout<<"Could not open input file: "<<std::endl;
      return false;
    }
  }

  //Need to check first input to get the setup...I do not think it is necessary
  std::cout <<"=============================================================" << std::endl;
  std::cout<<"Input name set to: "<<RootInputName.Data() <<std::endl;
  std::cout<<"Output name set to: "<<RootOutputName.Data() <<std::endl;
  if (!Convert) std::cout<<"Calib name set to: "<<RootCalibInputName.Data() <<std::endl;
  std::cout <<"=============================================================" << std::endl;
  if(!RootInputName.IsNull()){
    //File exist?
    RootInput=new TFile(RootInputName.Data(),"READ");
    if(RootInput->IsZombie()){
      std::cout<<"Error opening '"<<RootInputName<<"', does the file exist?"<<std::endl;
      return false;
    }

    //Retrieve info, start with setup, only if its not to be overwritten
    if (!OverWriteSetup){
      TsetupIn = (TTree*) RootInput->Get("Setup");
      if(!TsetupIn){
        std::cout<<"Could not retrieve the Setup tree, leaving"<<std::endl;
        return false;
      }
      setup=Setup::GetInstance();
      std::cout<<"Setup add "<<setup<<std::endl;
      //matchingbranch=TsetupIn->SetBranchAddress("setup",&setup);
      matchingbranch=TsetupIn->SetBranchAddress("setup",&rswptr);
      if(matchingbranch<0){
        std::cout<<"Error retrieving Setup info from the tree"<<std::endl;
        return false;
      }
      std::cout<<"Entries "<<TsetupIn->GetEntries()<<std::endl;
      TsetupIn->GetEntry(0);
      setup->Initialize(*rswptr);
      std::cout<<"Reading "<<RootInput->GetName()<<std::endl;
      std::cout<<"Setup Info "<<setup->IsInit()<<"  and  "<<setup->GetCellID(0,0)<<std::endl;
    }

    //Retrieve info, existing data?
    TdataIn = (TTree*) RootInput->Get("Data");
    if(!TdataIn){
      std::cout<<"Could not retrieve the Data tree, leaving"<<std::endl;
      return false;
    }
    matchingbranch=TdataIn->SetBranchAddress("event",&eventptr);
    if(matchingbranch<0){
      std::cout<<"Error retrieving Event info from the tree"<<std::endl;
      return false;
    }
    
    // Read calib object directly from input data file default!
    TcalibIn = (TTree*) RootInput->Get("Calib");
    if(!TcalibIn){
      std::cout<<"Could not retrieve Calib tree, leaving"<<std::endl;
      //return false;
    }
    else {
      matchingbranch=TcalibIn->SetBranchAddress("calib",&calibptr);
      if(matchingbranch<0){
        std::cout<<"Error retrieving calibration info from the tree"<<std::endl;
        TcalibIn=nullptr;
      }
      std::cout << "Retrieved calib object from input root file" << std::endl;
    }
    
    //All good
  }
  else if(!Convert){
    std::cout<<"Explicit Input option mandatory except for convertion ASCII -> ROOT"<<std::endl;
    return false;
  }  
  
  //Setup Output files
  if(!RootOutputName.IsNull()){    
    if (!Convert){
      TString temp = RootOutputName;
      temp         = temp.ReplaceAll(".root","_Hists.root");
      SetRootOutputHists(temp);
      // std::cout << "creating additional histo file: " << RootOutputNameHist.Data() << " tree in : "<< RootOutputName.Data() << std::endl;
    }
    
    if (!ExtractToAPhase && !IsVisualizeWaveform) {
      bool sCOF = CreateOutputRootFile();
      if (!sCOF) return false;
      TsetupOut = new TTree("Setup","Setup");
      setup=Setup::GetInstance();
      //TsetupOut->Branch("setup",&setup);
      TsetupOut->Branch("setup",&rsw);
      if(!NoEventTreeWrite) {
        TdataOut = new TTree("Data","Data");
        TdataOut->Branch("event",&event);
      }
      TcalibOut = new TTree("Calib","Calib");
      TcalibOut->Branch("calib",&calib);
    } else {
      std::cout << "No tree output needed, not creating file" << std::endl;
    }
  }
  else if (!SaveCalibOnly){
    std::cout<<"Output option mandatory except when converting"<<std::endl;
    return false;
  }
  
  if(!RootCalibInputName.IsNull()){
    RootCalibInput=new TFile(RootCalibInputName.Data(),"READ");
    if(RootCalibInput->IsZombie()){
      std::cout<<"Error opening '"<<RootCalibInputName<<"', does the file exist?"<<std::endl;
      return false;
    }
    TcalibIn = nullptr;
    TcalibIn = (TTree*) RootCalibInput->Get("Calib");
    if(!TcalibIn){
      std::cout<<"Could not retrieve Calib tree, leaving"<<std::endl;
      return false;
    } else {
      std::cout<<"Retrieved calib object from external input! " << RootCalibInputName <<std::endl;
    }
    matchingbranch=TcalibIn->SetBranchAddress("calib",&calibptr);
    if(matchingbranch<0){
      std::cout<<"Error retrieving calibration info from the tree"<<std::endl;
      return false;
    }else {
      std::cout<<"Correctly set branch for external calib input."<<std::endl;
    }
    
  }

  if(!RootCalibOutputName.IsNull() && SaveCalibOnly){
    std::cout << "entered here" << std::endl;
    RootCalibOutput=new TFile(RootCalibOutputName.Data(),"RECREATE");
    if(RootCalibOutput->IsZombie()){
      std::cout<<"Error opening '"<<RootCalibOutputName<<"', does the file exist?"<<std::endl;
      return false;
    }
    
    if (RootOutputName.IsNull()){
      TsetupOut = new TTree("Setup","Setup");
      setup=Setup::GetInstance();
      //TsetupOut->Branch("setup",&setup);
      TsetupOut->Branch("setup",&rsw);
      TcalibOut = new TTree("Calib","Calib");
      TcalibOut->Branch("calib",&calib);
    }
  }

  if(!RootPedestalInputName.IsNull()){
    RootPedestalInput = new TFile(RootPedestalInputName.Data(),"READ");
    if(RootPedestalInput->IsZombie()){
      std::cout<<"Error opening '"<<RootPedestalInputName<<"', does the file exist?"<<std::endl;
      return false;
    }
    TcalibIn = (TTree*) RootPedestalInput->Get("Calib");
    if(!TcalibIn){
      std::cout<<"Could not retrieve Calib tree, leaving"<<std::endl;
      return false;
    } else {
      std::cout<<"Retrieved calib object from external input for pedestals!"<<std::endl;
    }
    matchingbranch=TcalibIn->SetBranchAddress("calib",&calibptr);
    if(matchingbranch<0){
      std::cout<<"Error retrieving calibration info from the tree"<<std::endl;
      return false;
    }else {
      std::cout<<"Correctly set branch for external calib for pedestal input."<<std::endl;
    }
    //std::cout<<"Did the address changed? "<<&calib<<std::endl;
  }
  
  if(!MapInputName.IsNull()){
    MapInput.open(MapInputName.Data(),std::ios::in);
    if(!MapInput.is_open()){
      std::cout<<"Could not open mapping file: "<<MapInputName<<std::endl;
      return false;
    }
  }
  std::cout <<"=============================================================" << std::endl;
  std::cout <<" Basic setup complete" << std::endl;
  std::cout <<"=============================================================" << std::endl;
  return true;    
}

// ****************************************************************************
// Primary process function to start all calibrations
// ****************************************************************************
bool Analyses::Process(void){
  bool status = true;
  ROOT::EnableImplicitMT();
  
  if(Convert){
    std::cout << "Converting !" << std::endl;
    if (HGCROC) {
      // Set waveform builder
      waveform_fit_base *waveform_builder = nullptr;
      // waveform_builder = new crystal_ball_fit();

      // // Set the parameters based off what I found in the stand alone analysis
      // // Alpha
      // waveform_builder->set_parameter(0, 1.1);  // Initial value
      // waveform_builder->set_parameter(10, 1);   // Lower bound
      // waveform_builder->set_parameter(20, 1.2); // Uppser bound

      // // n
      // waveform_builder->set_parameter(1, 0.3);
      // waveform_builder->set_parameter(11, 0.2);
      // waveform_builder->set_parameter(21, 0.6);

      // // x_bar
      // waveform_builder->set_parameter(2, 0.7);
      // waveform_builder->set_parameter(12, 0.5);
      // waveform_builder->set_parameter(22, 4.5);

      // // sigma
      // waveform_builder->set_parameter(3, 0.3);
      // waveform_builder->set_parameter(13, 0.25);
      // waveform_builder->set_parameter(23, 0.65);

      // // N
      // waveform_builder->set_parameter(4, 0);
      // waveform_builder->set_parameter(14, 0);
      // waveform_builder->set_parameter(24, 2000);

      // // Offset
      // waveform_builder->set_parameter(5, 100);  // This needs to become pedestals eventually... 
      // waveform_builder->set_parameter(15, 0);
      // waveform_builder->set_parameter(25, 160);

      if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101){
        waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
      } else {
        waveform_builder = new max_sample_fit();
      }
      std::cout << "Running HGCROC conversion" << std::endl;
      status=run_hgcroc_conversion(this, waveform_builder);
      delete waveform_builder;
    } else {
      if (!(GetASCIIinputName().EndsWith(".root"))){
        status=ConvertASCII2Root();
      } else {
        std::cout << "WARNING: This option should only be used for the 2023 SPS test beam for which the CAEN raw data was lost!" << std::endl;
        status=ConvertOldRootFile2Root();
      }
    }
  } // end if Convert
  
  if (OverWriteSetup){
    status=OverWriteSetupTree();
    return status;
  }
  
  // extract pedestal from pure pedestal runs (internal triggers)
  if(ExtractPedestal){
    status=GetPedestal();
    std::cout << "Starting Pedestal Extraction number " << std::endl << std::endl;
  }
  
  // extract pedestal from pure pedestal runs (internal triggers)
  if(ExtractToAPhase){
    status=EvaluateHGCROCToAPhases();
  }
  
  // copy existing calibration to other file
  if(ApplyTransferCalib){
    status=TransferCalib();
  }

  // copy existing calibration to other file
  if(ReextractLGHGCorr){
    status=ReevaluateLGHGCorr();
  }
  
  
  if (IsVisualizeWaveform){
    status=VisualizeWaveform();
  }
  // extract mip calibration 
  if(ExtractScaling){
    status=GetScaling();
  }
  
  // extract noise sample from trigger flagged files
  if(ReextractNoise){
    status=GetNoiseSampleAndRefitPedestal();
  }
  
  // rerun mip calibration based on triggers
  if (ExtractScalingImproved){
    status=GetImprovedScaling();
  }
  
  // copy full calibration to different file and calculate energy
  if(ApplyCalibration){
    status=Calibrate();
  }
  
  // reduce file to only noise triggers
  if(SaveNoiseOnly){
    status=SaveNoiseTriggersOnly();
  }
  
  // reduce file to only mip triggers
  if(SaveMipsOnly){
    status=SaveMuonTriggersOnly();
  }
  
  // skim HGCROC data to discard pure noise events
  if(SkimHGCROC){
    status=SkimHGCROCData();
  }
  
  // Evaluate local triggers and store new trigger primitives
  if(EvalLocalTriggers){
    status=RunEvalLocalTriggers();
  }
  
  // save calib to output only
  if (SaveCalibOnly){
    status = SaveCalibToOutputOnly();
  }
  return status;
} // end Analyses::Process()

// ****************************************************************************
// convert original ASCII file from CAEN output to root format
// ****************************************************************************
bool Analyses::ConvertASCII2Root(void){
  //============================================
  //Init first
  //============================================
  // initialize setup
  if (MapInputName.CompareTo("")== 0) {
      std::cerr << "ERROR: No mapping file has been provided, please make sure you do so! Aborting!" << std::endl;
      return false;
  }
  std::cout << "creating mapping " << std::endl;
  setup->Initialize(MapInputName.Data(),debug);
  // initialize run number file
  if (RunListInputName.CompareTo("")== 0) {
      std::cerr << "ERROR: No run list file has been provided, please make sure you do so! Aborting!" << std::endl;
      return false;
  }
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  // Clean up file headers
  TObjArray* tok=ASCIIinputName.Tokenize("/");
  // get file name
  TString file=((TObjString*)tok->At(tok->GetEntries()-1))->String();
  delete tok;
  tok=file.Tokenize("_");
  TString header=((TObjString*)tok->At(0))->String();
  delete tok;
  
  // Get run number from file & find necessary run infos
  TString RunString=header(3,header.Sizeof());
  std::map<int,RunInfo>::iterator it=ri.find(RunString.Atoi());
  //std::cout<<RunString.Atoi()<<"\t"<<it->second.species<<std::endl;
  event.SetRunNumber(RunString.Atoi());
  event.SetROtype(ReadOut::Type::Caen);
  event.SetBeamName(it->second.species);
  event.SetBeamID(it->second.pdg);
  event.SetBeamEnergy(it->second.energy);
  event.SetVop(it->second.vop);
  event.SetVov(it->second.vop-it->second.vbr);
  event.SetBeamPosX(it->second.posX);
  event.SetBeamPosY(it->second.posY);
  calib.SetRunNumber(RunString.Atoi());
  calib.SetVop(it->second.vop);
  calib.SetVov(it->second.vop-it->second.vbr);  
  calib.SetBCCalib(false);
  //============================================
  // Start decoding file
  //============================================
  TString aline         = "";
  TString versionCAEN   = "";
  TObjArray* tokens;
  std::map<int,std::vector<Caen> > tmpEvent;
  std::map<int,double> tmpTime;
  std::map<int,std::vector<Caen> >::iterator itevent;
  long tempEvtCounter   = 0;
  long writeEvtCounter  = 0;
  
  if (maxEvents != -1){
      std::cout << "**********************************************************************" << std::endl;
      std::cout << "*************************ATTENTION!************************************" << std::endl;
      std::cout << "Reconstruction of events will be aborted after " << maxEvents << "!" << std::endl;
      std::cout << "This was set manually! Make sure its what you desired!" << std::endl;
      std::cout << "**********************************************************************" << std::endl;
  }
  
  while(!ASCIIinput.eof()){                                                     // run till end of file is reached and read line by line
    aline.ReadLine(ASCIIinput);
    if(!ASCIIinput.good()) break;
    if(aline[0]=='/'){
      if (aline.Contains("File Format Version")){
        tokens      = aline.Tokenize(" ");
        versionCAEN = ((TObjString*)tokens->At(4))->String();
        std::cout << "File version: " << ((TObjString*)tokens->At(4))->String() << std::endl;
        
        if (!(versionCAEN.CompareTo("3.3") == 0 || versionCAEN.CompareTo("3.1") == 0)){
          std::cerr << "This version cannot be converted with the current code, please add the corresponding file format to the converter" << std::endl;
          tokens->Clear();
          delete tokens;
          return false;
        }  
        
        tokens->Clear();
        delete tokens;
      }
      else if(aline.Contains("Run start time")){
        tokens    = aline.Tokenize(" ");
        int year=((TObjString*)tokens->At(8))->String().Atoi();
        int month;
        TString Stringmonth=((TObjString*)tokens->At(5))->String();
        if(Stringmonth=="Jan") month=1;
        else if(Stringmonth=="Feb") month=2;
        else if(Stringmonth=="Mar") month=3;
        else if(Stringmonth=="Apr") month=4;
        else if(Stringmonth=="May") month=5;
        else if(Stringmonth=="Jun") month=6;
        else if(Stringmonth=="Jul") month=7;
        else if(Stringmonth=="Aug") month=8;
        else if(Stringmonth=="Sep") month=9;
        else if(Stringmonth=="Oct") month=10;
        else if(Stringmonth=="Nov") month=11;
        else if(Stringmonth=="Dec") month=12;
        int day=((TObjString*)tokens->At(6))->String().Atoi();
        int hour=((TString)((TObjString*)tokens->At(7))->String()(0,2)).Atoi();
        int min=((TString)((TObjString*)tokens->At(7))->String()(3,5)).Atoi();
        int sec=((TString)((TObjString*)tokens->At(7))->String()(6,8)).Atoi();
        TTimeStamp t=TTimeStamp(year,month,day,hour,min,sec);
        event.SetBeginRunTime(t);
        calib.SetBeginRunTime(t);
        tokens->Clear();
        delete tokens;
      }
      continue;
    }
    tokens=aline.Tokenize(" \t");
    tokens->SetOwner(true);
    
    if (versionCAEN.CompareTo("3.3") == 0){
      int Nfields=tokens->GetEntries();
      // std::cout << Nfields << std::endl;
      if(((TObjString*)tokens->At(0))->String()=="Brd") {
        tokens->Clear();
        delete tokens;
        continue;
      }
      //================================================================================
      // data format example
      // Brd  Ch       LG       HG        Tstamp_us        TrgID		NHits
      // 7  00       51       68     10203578.136            0		64
      // 7  01       55       75 
      //================================================================================
      if(Nfields!=7){
        std::cout<<"Unexpected number of fields"<<std::endl;
        std::cout<<"Expected 7, got: "<<Nfields<<", exit"<<std::endl;
        for(int j=0; j<Nfields;j++) std::cout<<j<<"  "<<((TObjString*)tokens->At(j))->String()<<std::endl;
        tokens->Clear();
        delete tokens;
        return -1;
      }
      int TriggerID=((TObjString*)tokens->At(5))->String().Atoi();
      int NHits=((TObjString*)tokens->At(6))->String().Atoi();
      double Time = ((TObjString*)tokens->At(4))->String().Atof();
      Caen aTile;
      int aBoard=((TObjString*)tokens->At(0))->String().Atoi();
      int achannel=((TObjString*)tokens->At(1))->String().Atoi();
      aTile.SetE(((TObjString*)tokens->At(3))->String().Atoi());//To Test
      aTile.SetADCHigh(((TObjString*)tokens->At(3))->String().Atoi());
      aTile.SetADCLow (((TObjString*)tokens->At(2))->String().Atoi());
      tokens->Clear();
      delete tokens;
      aTile.SetCellID(setup->GetCellID(aBoard,achannel));
      itevent=tmpEvent.find(TriggerID);

      if(itevent!=tmpEvent.end()){
        tmpTime[TriggerID]+=Time;
        if (aTile.GetCellID() != -1){
          itevent->second.push_back(aTile);
        } else {
          if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
        }
        for(int ich=1; ich<NHits; ich++){
          aline.ReadLine(ASCIIinput);
          tokens=aline.Tokenize(" ");
          tokens->SetOwner(true);
          Nfields=tokens->GetEntries();
          if(Nfields!=4){
            std::cout<<"Expecting 4 fields but read "<<Nfields << " at event " << tempEvtCounter <<std::endl;
            return -1;
          }
          achannel=((TObjString*)tokens->At(1))->String().Atoi();
          aTile.SetE(((TObjString*)tokens->At(3))->String().Atoi());//To Test
          aTile.SetADCHigh(((TObjString*)tokens->At(3))->String().Atoi());
          aTile.SetADCLow (((TObjString*)tokens->At(2))->String().Atoi());
          aTile.SetCellID(setup->GetCellID(aBoard,achannel));

          if (aTile.GetCellID() != -1){
            itevent->second.push_back(aTile);
          } else {
            if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
          }
          tokens->Clear();
          delete tokens;
        }
        // std::cout << itevent->second.size() << "\t" << setup->GetTotalNbChannels() << std::endl;

        if((int)itevent->second.size()==setup->GetTotalNbChannels()/*8*64*/){
          //Fill the tree the event is complete and erase from the map
          event.SetTimeStamp(tmpTime[TriggerID]/setup->GetNMaxROUnit());
          if(debug==1000){
            std::cerr<<event.GetTimeStamp()<<std::endl;
          }
          event.SetEventID(itevent->first);
          for(std::vector<Caen>::iterator itv=itevent->second.begin(); itv!=itevent->second.end(); ++itv){
            event.AddTile(new Caen(*itv));
          }
          TdataOut->Fill();
          writeEvtCounter++;
          tmpEvent.erase(itevent);
          tmpTime.erase(TriggerID);
        } 
      } else {
        //This is a new event;
        tempEvtCounter++;                                                                   // in crease event counts for monitoring of progress
        if ( maxEvents != -1 && tempEvtCounter > maxEvents){                                // abort reading of file at fixed number of events
          std::cout << "Manually aborted reading of file at:  " <<  maxEvents << " events" << std::endl;
          
          RootOutput->cd();
          // setup 
          RootSetupWrapper rswtmp=RootSetupWrapper(setup);
          rsw=rswtmp;
          TsetupOut->Fill();
          // calib
          TcalibOut->Fill();
          TcalibOut->Write();
          // event data
          TdataOut->Fill();
          TsetupOut->Write();
          TdataOut->Write();
          
          double effi = 0;
          if (tempEvtCounter > 0) 
            effi = (double)writeEvtCounter/tempEvtCounter;
          std::cout << "Run nr: " << event.GetRunNumber() << "\t"<< "Events written to file: " << writeEvtCounter << "\t effi: "<< effi<< std::endl;
          if (writeEvtCounter < 2){
            std::cout << "ERROR: Only " << writeEvtCounter << " events were written, something didn't go right, please check your mapping file!" << std::endl; 
          }
          TH1D* hEvents = new TH1D( "hNEvents","event category; events",  2,-0.5,1.5);
          hEvents->SetBinContent(1, tempEvtCounter);
          hEvents->SetBinContent(2, writeEvtCounter);
          hEvents->Write();
                    
          break;                         
        }

        if (tempEvtCounter%5000 == 0 && debug > 0) std::cout << "Converted " <<  tempEvtCounter << " events" << std::endl;
        // if (tempEvtCounter > 1000) continue;
        std::vector<Caen> vCaen;
        if (aTile.GetCellID() != -1){
          vCaen.push_back(aTile);
        } else {
          if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
        }
        for(int ich=1; ich<NHits; ich++){
          aline.ReadLine(ASCIIinput);
          tokens=aline.Tokenize(" ");
          tokens->SetOwner(true);
          Nfields=tokens->GetEntries();
          if(Nfields!=4){
            std::cout<<"Expecting 4 fields but read "<<Nfields<< " at event " << tempEvtCounter <<std::endl;
            return -1;
          }
          achannel=((TObjString*)tokens->At(1))->String().Atoi();
          aTile.SetE(((TObjString*)tokens->At(3))->String().Atoi());//To Test
          aTile.SetADCHigh(((TObjString*)tokens->At(3))->String().Atoi());
          aTile.SetADCLow (((TObjString*)tokens->At(2))->String().Atoi());
          aTile.SetCellID(setup->GetCellID(aBoard,achannel));
          if (aTile.GetCellID() != -1){
            vCaen.push_back(aTile);
          } else {
            if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
          }
          tokens->Clear();
          delete tokens;
        }       
        tmpTime[TriggerID]=Time;
        tmpEvent[TriggerID]=vCaen;
        
        // std::cout << vCaen.size() << "\t" << setup->GetTotalNbChannels() << std::endl;
        if((int)vCaen.size()==setup->GetTotalNbChannels()/*8*64*/){
          itevent=tmpEvent.find(TriggerID);
          //Fill the tree the event is complete and erase from the map
          event.SetTimeStamp(tmpTime[TriggerID]/setup->GetNMaxROUnit());
          if(debug==1000){
            std::cerr<<event.GetTimeStamp()<<std::endl;
          }
          event.SetEventID(itevent->first);
          for(std::vector<Caen>::iterator itv=vCaen.begin(); itv!=vCaen.end(); ++itv){
            event.AddTile(new Caen(*itv));
          }
          TdataOut->Fill();
          writeEvtCounter++;
          tmpEvent.erase(itevent);
          tmpTime.erase(TriggerID);
        } 
      }
    } else if (versionCAEN.CompareTo("3.1") == 0){
      int Nfields=tokens->GetEntries();
      if(((TObjString*)tokens->At(0))->String()=="Tstamp_us") {
        tokens->Clear();
        delete tokens;
        continue;
      }
      
      //================================================================================
      // data format example
      //   Tstamp_us        TrgID   Brd  Ch       LG       HG
      // 4970514.360            0    01  00       49       46 
      //                             01  01       49       35 
      //================================================================================
      
      if(Nfields!=6){
        std::cout<<"Unexpected number of fields"<<std::endl;
        std::cout<<"Expected 6, got: "<<Nfields<<", exit"<<std::endl;
        for(int j=0; j<Nfields;j++) std::cout<<j<<"  "<<((TObjString*)tokens->At(j))->String()<<std::endl;
        tokens->Clear();
        delete tokens;
        return -1;
      }
      
      // std::cout << aline.Data() << std::endl;
      int TriggerID = ((TObjString*)tokens->At(1))->String().Atoi();
      int NHits     = 64;                                           // temporary fix
      double Time   = ((TObjString*)tokens->At(0))->String().Atof();
      Caen aTile;
      int aBoard    =((TObjString*)tokens->At(2))->String().Atoi();
      int achannel  =((TObjString*)tokens->At(3))->String().Atoi();
      aTile.SetE(((TObjString*)tokens->At(5))->String().Atoi());//To Test
      aTile.SetADCHigh(((TObjString*)tokens->At(5))->String().Atoi());
      aTile.SetADCLow (((TObjString*)tokens->At(4))->String().Atoi());
      tokens->Clear();
      delete tokens;
      aTile.SetCellID(setup->GetCellID(aBoard,achannel));
      itevent=tmpEvent.find(TriggerID);
      
      if(itevent!=tmpEvent.end()){
        tmpTime[TriggerID]+=Time;
        if (aTile.GetCellID() != -1){
          itevent->second.push_back(aTile);
        } else {
          if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
        }
        for(int ich=1; ich<NHits; ich++){
            aline.ReadLine(ASCIIinput);
            // std::cout << aline.Data() << std::endl;
            tokens=aline.Tokenize(" ");
            tokens->SetOwner(true);
            Nfields=tokens->GetEntries();
            
            if(Nfields!=4){
              std::cout<< "Current line :" << aline.Data() << std::endl;
              std::cout<<"Expecting 4 fields but read "<<Nfields << " at event " << tempEvtCounter <<std::endl;
              return -1;
            }
            achannel=((TObjString*)tokens->At(1))->String().Atoi();
            aTile.SetE(((TObjString*)tokens->At(3))->String().Atoi());//To Test
            aTile.SetADCHigh(((TObjString*)tokens->At(3))->String().Atoi());
            aTile.SetADCLow (((TObjString*)tokens->At(2))->String().Atoi());
            aTile.SetCellID(setup->GetCellID(aBoard,achannel));
            
            if (aTile.GetCellID() != -1){
              itevent->second.push_back(aTile);
            } else {
              if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
            }
            tokens->Clear();
            delete tokens;
        }
        if((int)itevent->second.size()==setup->GetTotalNbChannels()){
          //Fill the tree the event is complete and erase from the map
          event.SetTimeStamp(tmpTime[TriggerID]/setup->GetNMaxROUnit());
          event.SetEventID(itevent->first);
          if(debug==1000){
            std::cerr<<event.GetTimeStamp()<<std::endl;
          }
          for(std::vector<Caen>::iterator itv=itevent->second.begin(); itv!=itevent->second.end(); ++itv){
            event.AddTile(new Caen(*itv));
          }
          TdataOut->Fill();
          writeEvtCounter++;
          tmpEvent.erase(itevent);
          tmpTime.erase(TriggerID);
        } else {
          std::cout << "didn't fill" << (int)itevent->second.size()  <<  setup->GetTotalNbChannels()<< std::endl; 
        }
      } else {
        //This is a new event;
        tempEvtCounter++;                                                                   // in crease event counts for monitoring of progress
        if ( maxEvents != -1 && tempEvtCounter > maxEvents){                                // abort reading of file at fixed number of events
          std::cout << "Manually aborted reading of file at:  " <<  maxEvents << " events" << std::endl;
          
          RootOutput->cd();
          // setup 
          RootSetupWrapper rswtmp=RootSetupWrapper(setup);
          rsw=rswtmp;
          TsetupOut->Fill();
          // calib
          TcalibOut->Fill();
          TcalibOut->Write();
          // event data
          TdataOut->Fill();
          TsetupOut->Write();
          TdataOut->Write();
          
          double effi = 0;
          if (tempEvtCounter > 0) 
            effi = (double)writeEvtCounter/tempEvtCounter;
          std::cout << "Run nr: " << event.GetRunNumber() << "\t"<< "Events written to file: " << writeEvtCounter << "\t effi: "<< effi<< std::endl;
          if (writeEvtCounter < 2){
            std::cout << "ERROR: Only " << writeEvtCounter << " events were written, something didn't go right, please check your mapping file!" << std::endl; 
          }
          TH1D* hEvents = new TH1D( "hNEvents","event category; events",  2,-0.5,1.5);
          hEvents->SetBinContent(1, tempEvtCounter);
          hEvents->SetBinContent(2, writeEvtCounter);
          hEvents->Write();
          break;                         
        }
        if (tempEvtCounter%5000 == 0 && debug > 0) std::cout << "Converted " <<  tempEvtCounter << " events" << std::endl;
        std::vector<Caen> vCaen;
        
        if (aTile.GetCellID() != -1){
          vCaen.push_back(aTile);
        } else {
          if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
        }
        for(int ich=1; ich<NHits; ich++){
          aline.ReadLine(ASCIIinput);
          // std::cout << aline.Data() << std::endl;
          tokens=aline.Tokenize(" ");
          tokens->SetOwner(true);
          Nfields=tokens->GetEntries();
          if(Nfields!=4){
            std::cout<< "Current line :" << aline.Data() << std::endl;
            std::cout<<"Expecting 4 fields but read "<<Nfields << " at event " << tempEvtCounter <<std::endl;
            return -1;
          }
          achannel=((TObjString*)tokens->At(1))->String().Atoi();
          aTile.SetE(((TObjString*)tokens->At(3))->String().Atoi());//To Test
          aTile.SetADCHigh(((TObjString*)tokens->At(3))->String().Atoi());
          aTile.SetADCLow (((TObjString*)tokens->At(2))->String().Atoi());
          aTile.SetCellID(setup->GetCellID(aBoard,achannel));
          if (aTile.GetCellID() != -1){
            vCaen.push_back(aTile);
          } else {
            if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
          }
          tokens->Clear();
          delete tokens;
        }
        tmpTime[TriggerID]=Time;
        tmpEvent[TriggerID]=vCaen;
        
        if((int)vCaen.size()==setup->GetTotalNbChannels()/*8*64*/){
          itevent=tmpEvent.find(TriggerID);
          //Fill the tree the event is complete and erase from the map
          event.SetTimeStamp(tmpTime[TriggerID]/setup->GetNMaxROUnit());
          if(debug==1000){
            std::cerr<<event.GetTimeStamp()<<std::endl;
          }
          event.SetEventID(itevent->first);
          for(std::vector<Caen>::iterator itv=vCaen.begin(); itv!=vCaen.end(); ++itv){
            event.AddTile(new Caen(*itv));
          }
          TdataOut->Fill();
          writeEvtCounter++;
          tmpEvent.erase(itevent);
          tmpTime.erase(TriggerID);
        }
        
      }      
    }
  } // finished reading in file
  // 
  
  
  if (debug > 0) std::cout << "Converted a total of " <<  tempEvtCounter << " events" << std::endl;
  
  //============================================
  // Fill & write all trees to output file 
  //============================================
  RootOutput->cd();
  // setup 
  RootSetupWrapper rswtmp=RootSetupWrapper(setup);
  rsw=rswtmp;
  TsetupOut->Fill();
  // calib
  TcalibOut->Fill();
  TcalibOut->Write();
  // event data
  TdataOut->Fill();
  TsetupOut->Write();
  TdataOut->Write();

  double effi = 0;
  if (tempEvtCounter > 0) 
    effi = (double)writeEvtCounter/tempEvtCounter;
  std::cout << "Run nr: " << event.GetRunNumber() << "\t"<< "Events written to file: " << writeEvtCounter << "\t effi: "<< effi<< std::endl;
  if (writeEvtCounter < 2){
    std::cout << "ERROR: Only " << writeEvtCounter << " events were written, something didn't go right, please check your mapping file!" << std::endl; 
  }
  TH1D* hEvents = new TH1D( "hNEvents","event category; events",  2,-0.5,1.5);
  hEvents->SetBinContent(1, tempEvtCounter);
  hEvents->SetBinContent(2, writeEvtCounter);
  hEvents->Write();
  
  
  RootOutput->Close();
  return true;
} // end Analyses::ConvertASCII2Root()

// ****************************************************************************
// convert already processed root file from CAEN output to new root format
// ****************************************************************************
bool Analyses::ConvertOldRootFile2Root(void){
  //============================================
  //Init first
  //============================================
  // initialize setup
  if (MapInputName.CompareTo("")== 0) {
      std::cerr << "ERROR: No mapping file has been provided, please make sure you do so! Aborting!" << std::endl;
      return false;
  }
  setup->Initialize(MapInputName.Data(),debug);
  // initialize run number file
  if (RunListInputName.CompareTo("")== 0) {
      std::cerr << "ERROR: No run list file has been provided, please make sure you do so! Aborting!" << std::endl;
      return false;
  }
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  // Clean up file headers
  TObjArray* tok=ASCIIinputName.Tokenize("/");
  // get file name
  TString file=((TObjString*)tok->At(tok->GetEntries()-1))->String();
  delete tok;
  tok=file.Tokenize("_");
  TString header=((TObjString*)tok->At(0))->String();
  delete tok;
  
  // Get run number from file & find necessary run infos
  TString RunString=header(3,header.Sizeof());
  std::map<int,RunInfo>::iterator it=ri.find(RunString.Atoi());
  //std::cout<<RunString.Atoi()<<"\t"<<it->second.species<<std::endl;
  event.SetRunNumber(RunString.Atoi());
  event.SetROtype(ReadOut::Type::Caen);
  event.SetBeamName(it->second.species);
  event.SetBeamID(it->second.pdg);
  event.SetBeamEnergy(it->second.energy);
  event.SetVop(it->second.vop);
  event.SetVov(it->second.vop-it->second.vbr);
  event.SetBeamPosX(it->second.posX);
  event.SetBeamPosY(it->second.posY);
  calib.SetRunNumber(RunString.Atoi());
  calib.SetVop(it->second.vop);
  calib.SetVov(it->second.vop-it->second.vbr);  
  calib.SetBCCalib(false);
    // load tree
  TChain *const tt_event = new TChain("tree");
  if (ASCIIinputName.EndsWith(".root")) {                     // are we loading a single root tree?
      std::cout << "loading a single root file" << std::endl;
      tt_event->AddFile(ASCIIinputName);
      TFile testFile(ASCIIinputName.Data());
      if (testFile.IsZombie()){
        std::cout << Form("The file %s is not a root file or doesn't exit, please fix the file path", ASCIIinputName.Data()) << std::endl;
        return false;
      }

  } else {
      std::cout << "please try again this isn't a root file" << std::endl;
  } 
  if(!tt_event){ std::cout << "tree not found... returning!"<< std::endl; return false;}

  // Define tree variables
  Long64_t gTrID;
  Double_t gTRtimeStamp;
  const int gMaxChannels = 64;
  Long64_t* gBoard          = new Long64_t[gMaxChannels];
  Long64_t* gChannel        = new Long64_t[gMaxChannels];
  Long64_t* gLG             = new Long64_t[gMaxChannels];
  Long64_t* gHG             = new Long64_t[gMaxChannels];

  if (tt_event->GetBranchStatus("t_stamp") ){
    tt_event->SetBranchAddress("trgid",            &gTrID);
    tt_event->SetBranchAddress("t_stamp",          &gTRtimeStamp);
    tt_event->SetBranchAddress("board",            gBoard);
    tt_event->SetBranchAddress("channel",          gChannel);
    tt_event->SetBranchAddress("LG",               gLG);
    tt_event->SetBranchAddress("HG",               gHG);
  }
  
  Long64_t nEntriesTree                 = tt_event->GetEntries();
  std::cout << "Number of events in tree: " << nEntriesTree << std::endl;

  std::map<int,std::vector<Caen> > tmpEvent;
  std::map<int,double> tmpTime;
  for (Long64_t i=0; i<nEntriesTree;i++) {
    // load current event
    tt_event->GetEntry(i);  
    if (i%5000 == 0 && debug > 0) std::cout << "Converted " <<  i << " events" << std::endl;    
    int TriggerID = gTrID;
    double Time   = gTRtimeStamp;
    std::vector<Caen> vCaen;
    
    for(Int_t ch=0; ch<gMaxChannels; ch++){   
      Caen aTile;
      int aBoard      = gBoard[ch];
      int achannel    = gChannel[ch];
      aTile.SetE(gHG[ch]);//To Test
      aTile.SetADCHigh(gHG[ch]);
      aTile.SetADCLow (gLG[ch]);
      aTile.SetCellID(setup->GetCellID(aBoard,achannel));
      if (aTile.GetCellID() != -1){
        vCaen.push_back(aTile);
      } else {
        if(debug ==10) std::cout << "cell " << aBoard << "\t" << achannel << " wasn't active according to mapping file!" << std::endl;
      }
    }
    
     if((int)vCaen.size()==setup->GetTotalNbChannels()){
      //Fill the tree the event is complete and erase from the map
      event.SetTimeStamp(Time);
      if(debug==1000){
            std::cerr<<event.GetTimeStamp()<<std::endl;
      }
      event.SetEventID(TriggerID);
      for(std::vector<Caen>::iterator itv=vCaen.begin(); itv!=vCaen.end(); ++itv){
        event.AddTile(new Caen(*itv));
      }
      TdataOut->Fill();
      vCaen.clear();
    }
  } // finished reading the file

  // 
  if (debug > 0) std::cout << "Converted a total of " <<  nEntriesTree << " events" << std::endl;
  
  //============================================
  // Fill & write all trees to output file 
  //============================================
  RootOutput->cd();
  // setup 
  RootSetupWrapper rswtmp=RootSetupWrapper(setup);
  rsw=rswtmp;
  TsetupOut->Fill();
  // calib
  TcalibOut->Fill();
  TcalibOut->Write();
  // event data
  TdataOut->Fill();
  TsetupOut->Write();
  TdataOut->Write();

  RootOutput->Close();
  return true;
} // end Analyses::ConvertOldRootFile2Root()

// ****************************************************************************
// extract pedestral from dedicated data run, no other data in run 
// ****************************************************************************
bool Analyses::GetPedestal(void){
  std::cout<<"GetPedestal for maximium "<< setup->GetMaxCellID() << " cells" <<std::endl;
    
  std::cout << "PERFORMING PEDESTAL EXTRACTION" << std::endl << std::endl;
  // Event loop to fill histograms & output tree
  std::cout << "N max layers: " << setup->GetNMaxLayer() << "\t columns: " <<  setup->GetNMaxColumn() << "\t row: " << setup->GetNMaxRow() << "\t module: " <<  setup->GetNMaxModule() << std::endl;
  if(TcalibIn) TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  int evts=TdataIn->GetEntries();
  TdataIn->GetEntry(0);
  int runNr             = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumberPed(runNr);
  calib.SetBeginRunTimePed(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;

  // Get run info object
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  // Find detector config 
  DetConf::Type detConf = setup->GetDetectorConfig();
  if (it->second.detector == "FoCal-H")
    detConf = DetConf::Type::FocalH; 
  std::cout << "DETECTOR config: " << detConf << std::endl; 
  
  int maxChannelPerLayer          = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);
  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");  
  
  // create HG and LG histo's per channel
  TH2D* hspectraHGvsCellID      = new TH2D( "hspectraHG_vsCellID","ADC spectrum High Gain vs CellID; cell ID; ADC_{HG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,0,4000);
  hspectraHGvsCellID->SetDirectory(0);
  TH2D* hspectraLGvsCellID      = new TH2D( "hspectraLG_vsCellID","ADC spectrum Low Gain vs CellID; cell ID; ADC_{LG} (arb. units)  ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,0,4000);
  hspectraLGvsCellID->SetDirectory(0);
  TH1D* hMeanPedHGvsCellID      = new TH1D( "hMeanPedHG_vsCellID","mean Ped High Gain vs CellID ; cell ID; #mu_{noise, HG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMeanPedHGvsCellID->SetDirectory(0);
  TH2D* hspectraHGMeanVsLayer   = new TH2D( "hspectraHGMeanVsLayer","Mean Ped High Gain vs CellID; layer; brd channel; #mu_{Ped HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGMeanVsLayer->SetDirectory(0);
  TH2D* hspectraHGSigmaVsLayer  = new TH2D( "hspectraHGSigmaVsLayer","Mean Ped High Gain vs CellID; layer; brd channel; #sigma_{Ped HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGSigmaVsLayer->SetDirectory(0);
  TH1D* hMeanPedLGvsCellID      = new TH1D( "hMeanPedLG_vsCellID","mean Ped Low Gain vs CellID ; cell ID; #mu_{noise, LG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMeanPedLGvsCellID->SetDirectory(0);
  TH2D* hspectraLGMeanVsLayer   = new TH2D( "hspectraLGMeanVsLayer","Mean Ped Low Gain vs CellID; layer; brd channel; #mu_{PED LG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGMeanVsLayer->SetDirectory(0);
  TH2D* hspectraLGSigmaVsLayer  = new TH2D( "hspectraLGSigmaVsLayer","Mean Ped Low Gain vs CellID; layer; brd channel; #sigma_{Ped LG} (arb. units)",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGSigmaVsLayer->SetDirectory(0);

  TH2D* hPedMeanHGvsLG          = new TH2D( "hPedMeanHGvsLG","Mean Ped High Gain vs Low Gain; #mu_{noise, HG} (arb. units); #mu_{noise, LG} (arb. units)", 500, 0, 250, 500, 0, 250);
  hPedMeanHGvsLG->SetDirectory(0);
  
  ////////////////////////////////////////////////////////////////////////////////////////
  // HEAR YE HEAR YE HERE BEGINS NATHAN'S CODE
  std::cout << std::endl << std::endl << std::endl << std::endl << std::endl;
  std::cout << "HEAR YE HEAR YE HERE THE LORD EMILY OF THE LAND HAS DECREED THIS TO BE THE PLACE WHERE YOU START" << std::endl << std::endl;

  TCanvas* cFirstSampleIndv = new TCanvas("cFirstSampleIndv", "cFirstSampleIndv", 1200, 1200);
  TCanvas* cOneEventIndv = new TCanvas("cOneEventIndv", "cOneEventIndv", 1200, 1200);
  TCanvas* cFirstSample = new TCanvas("cFirstSample", "cFirstSample", 1200, 900);
  TCanvas* cOneEvent = new TCanvas("cOneEvent", "cOneEvent", 1200, 900);
  TCanvas* cTotal = new TCanvas("cTotal", "cTotal", 1200, 900);
  cFirstSampleIndv->Divide(10,10);
  cOneEventIndv->Divide(10,10);
  cFirstSample->Divide(1,2);
  cOneEvent->Divide(1,2);
  cTotal->Divide(1,2);


  /*
  TH2D* hPedSigmaHGvsLG = new TH2D("hPedSigmaHGvsLG", "Avg ADC Ped vs Sigma First Sample (HVScan2); #sigma_{noise, FirstSample} (arb. units); #sigma_{noise, AvgPed} (arb. units)", 100, 0, 2.5, 100, 0.2, 0.35);
  hPedSigmaHGvsLG->SetDirectory(0);

  TH1D* hPedSigmaHG = new TH1D("hPedSigmaHG", "Sigma First Sample (HVScan2); #sigma_{noise, FirstSample} (arb. units); Counts", 100, 0, 3);
  hPedSigmaHG->SetDirectory(0);

  TH1D* hPedConstHG = new TH1D("hPedConstHG", "First Sample Pedestal; ADC (arb. units); Counts", 150, 0, 200);
  hPedConstHG->SetDirectory(0);  

  TH1D* hPedSigmaLG = new TH1D("hPedSigmaLG", "Avg ADC Ped (HVScan2); #sigma_{noise, AvgPed} (arb. units); Counts", 100, 0, 3);
  hPedSigmaLG->SetDirectory(0);
  */
  

  std::cout << std::endl << std::endl << std::endl << std::endl << std::endl;
  std::cout << "AND THUS IS THE WILL OF EMILY POTTEBAUM" << std::endl << std::endl;

  

  //std::cout << hWaveFormBurns << std::endl;
  //std::cout << hWaveForm << std::endl;


  //////////////////////////////////////////////////////////////////////

  if (typeRO == ReadOut::Type::Caen) 
    std::cout << "Read-out type CAEN" << std::endl;
  else{
    std::cout << "Read-out type HGCROC" << std::endl;
    hPedMeanHGvsLG->GetYaxis()->SetTitle("#mu_{noise, wave} (arb. units)");
    hPedMeanHGvsLG->GetXaxis()->SetTitle("#mu_{noise, 0th sample} (arb. units)");
    hPedMeanHGvsLG->SetTitle("Pedestal Eval 0th sample vs wave");
    hspectraLGvsCellID->SetYTitle("ADC (arb. units) all samples");
  }

  
  std::map<int, TileSpectra> hSpectra;
  std::map<int, TileSpectra>::iterator ithSpectra;	

  // create output file for histos
  if (!CreateOutputRootHistFile()) return false;
  // entering histoOutput file
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->cd("IndividualCells");

  RootOutput->cd();
  
  std::vector<std::vector<int>> Burns_One_Event;
  std::vector<std::vector<int>> Burns_First_Sample;
  std::vector<std::vector<int>> Burns_Second_Sample;
  std::vector<std::vector<int>> Burns_Third_Sample;
  std::vector<int> entry = {};

  //for(int i=0; i<evts && i < maxEvents; i++){
  for(int i=0; i<evts && i <= 10; i++){  // change the maxEvents to 0 for LG and 19 for HG to compare sigmas
    TdataIn->GetEntry(i);
    if (i%5000 == 0&& i > 0 && debug > 0) std::cout << "Reading " <<  i << "/" << evts << " events"<< std::endl;
    for(int j=0; j<event.GetNTiles(); j++){
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        if (i == 0 && debug > 2){
          std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        }
        ithSpectra=hSpectra.find(aTile->GetCellID());
        if(ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillCAEN(aTile->GetADCLow(),aTile->GetADCHigh());
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[aTile->GetCellID()]=TileSpectra("1stExtraction",aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()), event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[aTile->GetCellID()].FillCAEN(aTile->GetADCLow(),aTile->GetADCHigh());
          RootOutput->cd();
        }
        hspectraHGvsCellID->Fill(aTile->GetCellID(), aTile->GetADCHigh());
        hspectraLGvsCellID->Fill(aTile->GetCellID(), aTile->GetADCLow());
      }
      else if (typeRO == ReadOut::Type::Hgcroc){ // Process HGCROC Data
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        if (i == 0 && debug == 3 ){
          std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        }
        // if (debug > 3 && aTile->GetCellID() == 2 ){
          // std::bitset<10> pedBit(aTile->GetPedestal());
          // std::bitset<5> pedBit5bit(aTile->GetPedestal());
          // std::cout << aTile->GetPedestal() << "\t" << pedBit << "\t" << pedBit5bit << std::endl;
        // }
        
        // single tile debug info print
        if (debug > 10 ){
          aTile->PrintWaveFormDebugInfo(aTile->GetPedestal(), aTile->GetPedestal(), 1);
        }
        
        ithSpectra=hSpectra.find(aTile->GetCellID());
        if(ithSpectra!=hSpectra.end()){
          // Get the tile spectra if it already exists
          ithSpectra->second.FillExtHGCROCPed(aTile->GetADCWaveform(),aTile->GetPedestal());
        } else {
          // Make a new tile spectra if it isn't found
          RootOutputHist->cd("IndividualCells");
          hSpectra[aTile->GetCellID()]= TileSpectra("1stExtraction", 4, aTile->GetCellID(), calib.GetTileCalib(aTile->GetCellID()), event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[aTile->GetCellID()].FillExtHGCROCPed(aTile->GetADCWaveform(),aTile->GetPedestal());
          RootOutput->cd();
        }
        // std::cout << "Cell ID: " << aTile->GetCellID() << ", Tile E: " << aTile->GetPedestal() << std::endl;
        hspectraHGvsCellID->Fill(aTile->GetCellID(), aTile->GetPedestal());
        for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
          hspectraLGvsCellID->Fill(aTile->GetCellID(),aTile->GetADCWaveform().at(k));
        }
      
      if (i == 0) {
        for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
          entry = {i, j, k, aTile->GetADCWaveform().at(k)};
          Burns_One_Event.push_back(entry);
        }
      }
      
      if (i <= 10){
        for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
          if (k == 0) {
            entry = {i, j, k, aTile->GetADCWaveform().at(k)};
            Burns_First_Sample.push_back(entry);
          }
          if (k == 1) {
            entry = {i, j, k, aTile->GetADCWaveform().at(k)};
            Burns_Second_Sample.push_back(entry);
          }
          if (k == 2) {
            entry = {i, j, k, aTile->GetADCWaveform().at(k)};
            Burns_Third_Sample.push_back(entry);
          }
        }
      }
        
      }
    }
    RootOutput->cd();
    TdataOut->Fill();
  }

  /*
  std::cout << "The size of this is " << Burns_First_Sample.size() << std::endl;
  std::cout << "The size of this is " << Burns_One_Event.size() << std::endl;
  for (const auto& row : Burns_First_Sample) {      
    for (const auto& val : row) {     
        std::cout << val << " "; 
    }
    std::cout << "\n"; 
  }
  */


  int z=1;
  std::vector<double> Burns_First_Sample_Ped;
  std::vector<double> Burns_Second_Sample_Ped;
  std::vector<double> Burns_Third_Sample_Ped;
  std::vector<double> Burns_One_Event_Ped;
  for (const auto& row : Burns_One_Event) {
    for (const auto& val : row) {
      if (!(z%4)) {
        Burns_One_Event_Ped.push_back(val);   // this returns all pedestal values
      }
      ++z;
    }
  }

  for (const auto& row : Burns_First_Sample) {
    for (const auto& val : row) {
      if (!(z%4)) {
        Burns_First_Sample_Ped.push_back(val);   // this returns all pedestal values
      }
      ++z;
    }
  }
  for (const auto& row : Burns_Second_Sample) {
    for (const auto& val : row) {
      if (!(z%4)) {
        Burns_Second_Sample_Ped.push_back(val);   // this returns all pedestal values
      }
      ++z;
    }
  }
  for (const auto& row : Burns_Third_Sample) {
    for (const auto& val : row) {
      if (!(z%4)) {
        Burns_Third_Sample_Ped.push_back(val);   // this returns all pedestal values
      }
      ++z;
    }
  }

  /*
  std::cout << "The size of both are:  " << std::endl;
  std::cout << "One Event:  " << Burns_One_Event_Ped.size() << std::endl;
  std::cout << "First Sample:  " << Burns_One_Event_Ped.size() << std::endl;
  for (int i=0; i<Burns_First_Sample_Ped.size(); i++) {
    std::cout << Burns_First_Sample_Ped[i] << std::endl;
  }
  std::cout << "THIS IS A BREAK WEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEE " << std::endl;
  for (int i=0; i<Burns_One_Event_Ped.size(); i++) {
    std::cout << Burns_One_Event_Ped[i] << std::endl;
  }
  */

  // BURNS FITTING PEDESTAL 
  
  TGraph* First_Sample_Graph[511];
  TGraph* Second_Sample_Graph[511];
  TGraph* Third_Sample_Graph[511];
  TGraph* One_Event_Graph[511];
  
  //TH1D* hPedSigmaHG = new TH1D("hPedSigmaHG", "Sigma First Sample (HVScan2); #sigma_{noise, FirstSample} (arb. units); Counts", 100, 0, 3);

  TH1D* One_Event_Mean_Hist = new TH1D("One_Event_Mean_Hist", "One Event Pedestal Mean (#mu_{noise, OneEvent}); ADC (arb. units); Counts", 70, 50, 120);
  TH1D* One_Event_Sigma_Hist = new TH1D("One_Event_Sigma_Hist", "One Event Pedestal Sigma (#sigma_{noise, OneEvent}); ADC (arb. units); Counts", 99, -1, 3);
  TH1D* First_Sample_Mean_Hist = new TH1D("First_Sample_Mean_Hist", "First Sample Pedestal Mean (#mu_{noise, FirstSample}); ADC (arb. units); Counts", 70, 50, 120);
  TH1D* First_Sample_Sigma_Hist = new TH1D("First_Sample_Sigma_Hist", "First Sample Pedestal Sigma (#sigma_{noise, FirstSample}); ADC (arb. units); Counts", 99, -1, 3);
  TH1D* Second_Sample_Mean_Hist = new TH1D("Second_Sample_Mean_Hist", "Second Sample Pedestal Mean (#mu_{noise, FirstSample}); ADC (arb. units); Counts", 70, 50, 120);
  TH1D* Second_Sample_Sigma_Hist = new TH1D("Second_Sample_Sigma_Hist", "Second Sample Pedestal Sigma (#sigma_{noise, FirstSample}); ADC (arb. units); Counts", 99, -1, 3);
  TH1D* Third_Sample_Mean_Hist = new TH1D("Third_Sample_Mean_Hist", "Third Sample Pedestal Mean (#mu_{noise, FirstSample}); ADC (arb. units); Counts", 70, 50, 120);
  TH1D* Third_Sample_Sigma_Hist = new TH1D("Third_Sample_Sigma_Hist", "Third Sample Pedestal Sigma (#sigma_{noise, FirstSample}); ADC (arb. units); Counts", 99, -1, 3);

  // fit both to a constant fit - using the same one
  TF1* constFit = new TF1("constFit", "pol0", 0, 150);
  constFit->SetLineWidth(2);
  constFit->SetLineStyle(kDashed);
  std::vector<std::vector<double>> One_Event_Parameters;
  std::vector<std::vector<double>> First_Sample_Parameters;
  std::vector<std::vector<double>> Second_Sample_Parameters;
  std::vector<std::vector<double>> Third_Sample_Parameters;
  std::vector<double> index;
  cOneEventIndv->cd();
  for (int i = 0; i < 11; i++) {
    index.push_back(i);
  }
  int num=0;
  std::cout << "Before filtering the size of One Event is " << Burns_One_Event_Ped.size() << std::endl;
  for (int i=0; i<Burns_One_Event_Ped.size(); i++) {
    if (Burns_One_Event_Ped[i-num] <= 10) {
      std::cout << "Value " << i << " is less than 10... erasing..." << std::endl;
      Burns_One_Event_Ped.erase(Burns_One_Event_Ped.begin() + (i-num));
      ++num;
    }
  }
  std::cout << "After filtering the size of One Event is " << Burns_One_Event_Ped.size() << std::endl << std::endl;
  for (int i=0; i<Burns_One_Event_Ped.size(); i++) {
    if (!(i%11)) {
      //++burns_num;
      cOneEventIndv->cd(i/11 + 1);
      
      One_Event_Graph[i/11] = new TGraph(11, index.data(), Burns_One_Event_Ped.data() + i);
      One_Event_Graph[i/11]->SetTitle(Form("One Event Graph Tile %d", i/11 + 1));
      One_Event_Graph[i/11]->GetXaxis()->SetTitle("Event Window (25 ns)");
      One_Event_Graph[i/11]->GetYaxis()->SetTitle("Pedestal Value ADC (arbitrary units)");
      One_Event_Graph[i/11]->GetYaxis()->SetRangeUser(50,120);
      One_Event_Graph[i/11]->SetMarkerStyle(5);
      One_Event_Graph[i/11]->Fit(constFit, "q");
      One_Event_Parameters.push_back({constFit->GetParameter(0), constFit->GetParError(0)});
      One_Event_Graph[i/11]->Draw("AP");
      /*
      One_Event_Graph[burns_num] = new TGraph(11, index.data(), Burns_One_Event_Ped.data() + i);
      One_Event_Graph[burns_num]->SetTitle(Form("One Event Graph Tile %d", burns_num));
      One_Event_Graph[burns_num]->GetXaxis()->SetTitle("Event Window (25 ns)");
      One_Event_Graph[burns_num]->GetYaxis()->SetTitle("Pedestal Value ADC (arbitrary units)");
      One_Event_Graph[burns_num]->SetMarkerStyle(5);
      One_Event_Graph[burns_num]->Fit(constFit, "q");
      One_Event_Graph[burns_num]->Draw("AP");
      */
    }
  }

  cFirstSampleIndv->cd();
  num=0;
  std::cout << "Before filtering the size of First Sample is " << Burns_First_Sample_Ped.size() << std::endl;
  for (int i=0; i<Burns_First_Sample_Ped.size(); i++) {
    if (Burns_First_Sample_Ped[i-num] <= 10) {
      std::cout << "Value " << i << " is less than 10... erasing..." << std::endl;
      Burns_First_Sample_Ped.erase(Burns_First_Sample_Ped.begin() + (i-num));
      ++num;
    }
  }
  std::cout << "After filtering the size of First Sample is " << Burns_First_Sample_Ped.size() << std::endl << std::endl;

  num=0;
  std::cout << "Before filtering the size of Second Sample is " << Burns_Second_Sample_Ped.size() << std::endl;
  for (int i=0; i<Burns_Second_Sample_Ped.size(); i++) {
    if (Burns_Second_Sample_Ped[i-num] <= 10) {
      std::cout << "Value " << i << " is less than 10... erasing..." << std::endl;
      Burns_Second_Sample_Ped.erase(Burns_Second_Sample_Ped.begin() + (i-num));
      ++num;
    }
  }
  std::cout << "After filtering the size of Second Sample is " << Burns_Second_Sample_Ped.size() << std::endl << std::endl;

  num=0;
  std::cout << "Before filtering the size of Third Sample is " << Burns_Third_Sample_Ped.size() << std::endl;
  for (int i=0; i<Burns_Third_Sample_Ped.size(); i++) {
    if (Burns_Third_Sample_Ped[i-num] <= 10) {
      std::cout << "Value " << i << " is less than 10... erasing..." << std::endl;
      Burns_Third_Sample_Ped.erase(Burns_Third_Sample_Ped.begin() + (i-num));
      ++num;
    }
  }
  std::cout << "After filtering the size of Third Sample is " << Burns_Third_Sample_Ped.size() << std::endl << std::endl;

  for (int i=0; i<Burns_First_Sample_Ped.size(); i++) {
    if (!(i%11)) {
      //++burns_num;
      cFirstSampleIndv->cd(i/11 + 1);
      
      First_Sample_Graph[i/11] = new TGraph(11, index.data(), Burns_First_Sample_Ped.data() + i);
      First_Sample_Graph[i/11]->SetTitle(Form("First Sample Graph Tile %d", i/11 + 1));
      First_Sample_Graph[i/11]->GetXaxis()->SetTitle("Event Window (25 ns)");
      First_Sample_Graph[i/11]->GetYaxis()->SetTitle("Pedestal Value ADC (arbitrary units)");
      First_Sample_Graph[i/11]->GetYaxis()->SetRangeUser(50,120);
      First_Sample_Graph[i/11]->SetMarkerStyle(5);
      First_Sample_Graph[i/11]->Fit(constFit, "q");
      First_Sample_Parameters.push_back({constFit->GetParameter(0), constFit->GetParError(0)});
      First_Sample_Graph[i/11]->Draw("AP");

      Second_Sample_Graph[i/11] = new TGraph(11, index.data(), Burns_Second_Sample_Ped.data() + i);
      Second_Sample_Graph[i/11]->SetTitle(Form("Second Sample Graph Tile %d", i/11 + 1));
      Second_Sample_Graph[i/11]->GetXaxis()->SetTitle("Event Window (25 ns)");
      Second_Sample_Graph[i/11]->GetYaxis()->SetTitle("Pedestal Value ADC (arbitrary units)");
      Second_Sample_Graph[i/11]->GetYaxis()->SetRangeUser(50,120);
      Second_Sample_Graph[i/11]->SetMarkerStyle(5);
      Second_Sample_Graph[i/11]->Fit(constFit, "q");
      Second_Sample_Parameters.push_back({constFit->GetParameter(0), constFit->GetParError(0)});
      Second_Sample_Graph[i/11]->Draw("AP");

      Third_Sample_Graph[i/11] = new TGraph(11, index.data(), Burns_Third_Sample_Ped.data() + i);
      Third_Sample_Graph[i/11]->SetTitle(Form("Third Sample Graph Tile %d", i/11 + 1));
      Third_Sample_Graph[i/11]->GetXaxis()->SetTitle("Event Window (25 ns)");
      Third_Sample_Graph[i/11]->GetYaxis()->SetTitle("Pedestal Value ADC (arbitrary units)");
      Third_Sample_Graph[i/11]->GetYaxis()->SetRangeUser(50,120);
      Third_Sample_Graph[i/11]->SetMarkerStyle(5);
      Third_Sample_Graph[i/11]->Fit(constFit, "q");
      Third_Sample_Parameters.push_back({constFit->GetParameter(0), constFit->GetParError(0)});
      Third_Sample_Graph[i/11]->Draw("AP");
    }
  }

  for (int i=0; i<One_Event_Parameters.size();i++){
    One_Event_Mean_Hist->Fill(One_Event_Parameters[i][0]);
    One_Event_Sigma_Hist->Fill(One_Event_Parameters[i][1]);
  }

  for (int i=0; i<First_Sample_Parameters.size();i++){
    First_Sample_Mean_Hist->Fill(First_Sample_Parameters[i][0]);
    First_Sample_Sigma_Hist->Fill(First_Sample_Parameters[i][1]);
    Second_Sample_Mean_Hist->Fill(Second_Sample_Parameters[i][0]);
    Second_Sample_Sigma_Hist->Fill(Second_Sample_Parameters[i][1]);
    Third_Sample_Mean_Hist->Fill(Third_Sample_Parameters[i][0]);
    Third_Sample_Sigma_Hist->Fill(Third_Sample_Parameters[i][1]);
  }
  

  cFirstSample->cd(1);
  First_Sample_Mean_Hist->SetTitle("1st, 2nd, and 3rd Pedestal Means");
  First_Sample_Mean_Hist->Draw();
  Second_Sample_Mean_Hist->SetLineColor(kGreen);
  Second_Sample_Mean_Hist->Draw("SAME");
  Second_Sample_Mean_Hist->SetLineColor(kOrange);
  Third_Sample_Mean_Hist->Draw("SAME");

  TLegend* t3 = new TLegend(0.15, 0.75, 0.35, 0.85);
	t3->AddEntry(First_Sample_Mean_Hist, "#mu of the First Sample", "l");
  t3->AddEntry(Second_Sample_Mean_Hist, "#mu of the Second Sample", "l");
  t3->AddEntry(Third_Sample_Mean_Hist, "#mu of the Third Sample", "l");
  t3->Draw("SAME");

  cFirstSample->cd(2);
  First_Sample_Sigma_Hist->SetTitle("1st, 2nd, and 3rd Pedestal Sigmas");
  First_Sample_Sigma_Hist->Draw();
  Second_Sample_Mean_Hist->SetLineColor(kGreen);
  Second_Sample_Sigma_Hist->Draw("SAME");
  Second_Sample_Mean_Hist->SetLineColor(kOrange);
  Third_Sample_Sigma_Hist->Draw("SAME");

  TLegend* t4 = new TLegend(0.15, 0.75, 0.35, 0.85);
	t4->AddEntry(First_Sample_Sigma_Hist, "#sigma of the First Sample", "l");
  t4->AddEntry(Second_Sample_Sigma_Hist, "#sigma of the Second Sample", "l");
  t4->AddEntry(Third_Sample_Sigma_Hist, "#sigma of the Third Sample", "l");
  t4->Draw("SAME");

  cOneEvent->cd(1);
  One_Event_Mean_Hist->Draw();
  cOneEvent->cd(2);
  One_Event_Sigma_Hist->Draw();

  TLegend* t = new TLegend(0.15, 0.75, 0.35, 0.85);
	t->AddEntry(First_Sample_Mean_Hist, "#mu of the First Sample", "l");
  t->AddEntry(Second_Sample_Mean_Hist, "#mu of the Second Sample", "l");
  t->AddEntry(Third_Sample_Mean_Hist, "#mu of the Third Sample", "l");
	t->AddEntry(One_Event_Mean_Hist, "#mu of the One Event", "l");

  TLegend* t2 = new TLegend(0.15, 0.75, 0.35, 0.85);
	t2->AddEntry(First_Sample_Sigma_Hist, "#sigma of the First Sample", "l");
  t2->AddEntry(Second_Sample_Sigma_Hist, "#sigma of the Second Sample", "l");
  t2->AddEntry(Third_Sample_Sigma_Hist, "#sigma of the Third Sample", "l");
	t2->AddEntry(One_Event_Sigma_Hist, "#sigma of the One Event", "l");

  cTotal->cd(1);
  One_Event_Mean_Hist->SetTitle("#mu of Both Pedestal Methods");
  One_Event_Mean_Hist->Draw();
  First_Sample_Mean_Hist->SetLineColor(kGreen);
  First_Sample_Mean_Hist->Draw("SAME");
  Second_Sample_Mean_Hist->SetLineColor(kOrange);
  Second_Sample_Mean_Hist->Draw("SAME");
  Third_Sample_Mean_Hist->SetLineColor(kMagenta);
  Third_Sample_Mean_Hist->Draw("SAME");
  t->Draw("SAME");
  cTotal->cd(2);
  One_Event_Sigma_Hist->SetTitle("#sigma of Both Pedestal Methods");
  One_Event_Sigma_Hist->Draw();
  First_Sample_Sigma_Hist->SetLineColor(kGreen);
  First_Sample_Sigma_Hist->Draw("SAME");
  Second_Sample_Sigma_Hist->SetLineColor(kOrange);
  Second_Sample_Sigma_Hist->Draw("SAME");
  Third_Sample_Sigma_Hist->SetLineColor(kMagenta);
  Third_Sample_Sigma_Hist->Draw("SAME");
  t2->Draw("SAME");
  cOneEventIndv->SaveAs("Burns_Stuff/OneEvent100_Tiles.pdf");
  cFirstSampleIndv->SaveAs("Burns_Stuff/FirstSample100_Tiles.pdf");
  cOneEvent->SaveAs("Burns_Stuff/OneEventMeanAndSigma.pdf");
  cFirstSample->SaveAs("Burns_Stuff/FirstSampleMeanAndSigma.pdf");
  cTotal->SaveAs("Burns_Stuff/FullOverlay.pdf");

  /*
  std::cout << "The size of this is " << One_Event_Parameters.size() << std::endl;
  std::cout << "The size of this is " << First_Sample_Parameters.size() << std::endl;
  for (const auto& row : One_Event_Parameters) {      
    for (const auto& val : row) {     
        std::cout << val << " "; 
    }
    std::cout << "\n"; 
  }
  */

  //==================================================================================
  // fit pedestal
  //==================================================================================
  double* parameters=new double[8];
  bool isGood  = true;
  bool isGood2 = true;

  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
    if ( debug > 2) std::cout << ((TString)setup->DecodeCellID(ithSpectra->second.GetCellID())).Data() << std::endl;
    // std::cerr << "Fitting noise for cell ID: " << ithSpectra->second.GetCellID() << std::endl;
    isGood=ithSpectra->second.FitNoise(parameters, yearData, false);

    if (!isGood && !(typeRO == ReadOut::Type::Hgcroc)) {
      std::cerr << "Noise fit failed for cell ID: " << ithSpectra->second.GetCellID() << std::endl;
      continue;
    }

    if (typeRO == ReadOut::Type::Hgcroc){
      isGood2=ithSpectra->second.FitPedConstWave(debug);

      if (!isGood && !isGood2) {
        std::cerr << "both noise fits failed " << ithSpectra->second.GetCellID() << std::endl;
        continue;
      } else {
        if (!isGood2) std::cerr << "Noise-wave form fit failed for cell ID: " << ithSpectra->second.GetCellID() << std::endl;
        if (!isGood){
          std::cerr << "1D Noise fit failed for cell ID: " << ithSpectra->second.GetCellID() << std::endl;
          parameters[4] = -1;
          parameters[5] = -1;
          parameters[6] = -1;
          parameters[7] = -1;
        }
      }
    }
    int cellID    = ithSpectra->second.GetCellID();
    int layer     = setup->GetLayer(cellID);
    int chInLayer = setup->GetChannelInLayerFull(cellID, detConf);
    
    
    
    hMeanPedHGvsCellID->SetBinContent(hMeanPedHGvsCellID->FindBin(cellID), parameters[4]);
    hMeanPedHGvsCellID->SetBinError  (hMeanPedHGvsCellID->FindBin(cellID), parameters[6]);
    hspectraHGMeanVsLayer->SetBinContent(hspectraHGMeanVsLayer->FindBin(layer,chInLayer), parameters[4]);
    hspectraHGMeanVsLayer->SetBinError(hspectraHGMeanVsLayer->FindBin(layer,chInLayer), parameters[5]);
    hspectraHGSigmaVsLayer->SetBinContent(hspectraHGSigmaVsLayer->FindBin(layer,chInLayer), parameters[6]);
    hspectraHGSigmaVsLayer->SetBinError(hspectraHGSigmaVsLayer->FindBin(layer,chInLayer), parameters[7]);
    if (typeRO == ReadOut::Type::Caen){
      hMeanPedLGvsCellID->SetBinContent(hMeanPedLGvsCellID->FindBin(cellID), parameters[0]);
      hMeanPedLGvsCellID->SetBinError  (hMeanPedLGvsCellID->FindBin(cellID), parameters[2]);
      hspectraLGMeanVsLayer->SetBinContent(hspectraLGMeanVsLayer->FindBin(layer,chInLayer), parameters[0]);
      hspectraLGMeanVsLayer->SetBinError(hspectraLGMeanVsLayer->FindBin(layer,chInLayer), parameters[1]);
      hspectraLGSigmaVsLayer->SetBinContent(hspectraLGSigmaVsLayer->FindBin(layer,chInLayer), parameters[2]);
      hspectraLGSigmaVsLayer->SetBinError(hspectraLGSigmaVsLayer->FindBin(layer,chInLayer), parameters[3]);

    } else if (isGood2 && typeRO == ReadOut::Type::Hgcroc){
      hMeanPedLGvsCellID->SetBinContent(hMeanPedLGvsCellID->FindBin(cellID), calib.GetPedestalMeanL(cellID));
      hMeanPedLGvsCellID->SetBinError  (hMeanPedLGvsCellID->FindBin(cellID), calib.GetPedestalSigL(cellID));
      hspectraLGMeanVsLayer->SetBinContent(hspectraLGMeanVsLayer->FindBin(layer,chInLayer), calib.GetPedestalMeanL(cellID));
      hspectraLGMeanVsLayer->SetBinError(hspectraLGMeanVsLayer->FindBin(layer,chInLayer), calib.GetPedestalSigL(cellID));
      
      // Burns Code Here!!
      //hPedMeanHGvsLG->Fill(parameters[4], calib.GetPedestalMeanL(cellID));
      //hPedSigmaHGvsLG->Fill(parameters[6], calib.GetPedestalSigL(cellID));
      //hPedSigmaHG->Fill(parameters[6]);
      //hPedSigmaLG->Fill(calib.GetPedestalSigL(cellID));
    }
  }

  /*
  std::cout << "Hey this is the data being applied to a constant fit" << std::endl;
  for(int i=0;i<HG_constFitData.size();i++) {
    std::cout << HG_constFitData[i] << std::endl;
    hPedConstHG->Fill(i);
  }

  hPedConstHG->Fit(constFit);
  double hPedSigmaHG_First20 = constFit->GetParameter(2);
  */

  //==================================================================================
  // Write Root Files with pure data tree & histo output
  //==================================================================================
  //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
  // Write tree output
  //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
  RootOutput->cd();
  // write output tree (copy of raw data)
  TdataOut->Write();
  // write setup tree (copy of raw data)
  TsetupIn->CloneTree()->Write();
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }
  // fill calib tree & write it  
  TcalibOut->Fill();
  TcalibOut->Write();
  // close open root output file
  RootOutput->Write();
  RootOutput->Close();
  
  //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
  // Write histoOutput file
  //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
  RootOutputHist->cd("IndividualCells");
  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
    ithSpectra->second.Write(true);
  }
  RootOutputHist->cd();
  hspectraHGvsCellID->Write();
  hMeanPedHGvsCellID->Write();
  hspectraHGMeanVsLayer->Write();
  hspectraHGSigmaVsLayer->Write();
  hPedMeanHGvsLG->Write();

  //c1->Divide(1,2);
  //c1->cd();
  //hPedConstHG->Draw();
  //c1->cd(2);
  //hPedSigmaLG->Draw();
  //c1->Update();
  //c1->SaveAs("Burns_TEST_HGConstFit.png");
  //c1->SaveAs("Burns_TEST.pdf");

  
  if (typeRO == ReadOut::Type::Caen){
    hspectraLGvsCellID->Write();
    hMeanPedLGvsCellID->Write();
    hspectraLGMeanVsLayer->Write(); 
    hspectraLGSigmaVsLayer->Write();
  } else {
    hspectraLGvsCellID->Write("hAllADC_vsCellID");
    hMeanPedLGvsCellID->GetYaxis()->SetTitle("#mu_{Ped ADC, wave} (arb. units)");
    hMeanPedLGvsCellID->Write("hMeanPedWave_vsCellID");
    hspectraLGMeanVsLayer->GetZaxis()->SetTitle("#mu_{Ped ADC, wave} (arb. units)");
    hspectraLGMeanVsLayer->Write("hspectraPedWaveMeanVsLayer");
  }
  // close open root hist output file
  RootOutputHist->Write();
  RootOutputHist->Close();
  // close open input root file
  RootInput->Close();

  
  //==================================================================================
  // Plotting 
  //==================================================================================  
  // create directory for plot output
  TString outputDirPlots = GetPlotOutputDir();
  gSystem->Exec("mkdir -p "+outputDirPlots);
  // general variable setup 
  double averagePedMeanHG = calib.GetAveragePedestalMeanHigh();
  double averagePedSigHG  = calib.GetAveragePedestalSigHigh();
  double averagePedMeanLG = calib.GetAveragePedestalMeanLow();
  double averagePedSigLG  = calib.GetAveragePedestalSigLow();

  //**********************************************************************
  // Create canvases for channel overview plotting
  //**********************************************************************
  Double_t textSizeRel = 0.035;
  StyleSettingsBasics("pdf");
  SetPlotStyle();
  
  TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1200);  // gives the page size
  DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);
  canvas2DCorr->SetLogz();
  
  // overview all spectra CAEN HG / HGCROC 0th sample ADC 
  if (typeRO == ReadOut::Type::Hgcroc) hspectraHGvsCellID->GetYaxis()->SetTitle("Pedestal ADC (arb units)");
  PlotSimple2D( canvas2DCorr, hspectraHGvsCellID, 300, setup->GetMaxCellID()+1, textSizeRel, Form("%s/HG_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true);
  
  // overview all spectra CAEN LG / HGCROC all sample ADC 
  if (typeRO == ReadOut::Type::Caen){
    PlotSimple2D( canvas2DCorr, hspectraLGvsCellID, 300, setup->GetMaxCellID()+1, textSizeRel, Form("%s/LG_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true);
  } else {
    PlotSimple2D( canvas2DCorr, hspectraLGvsCellID, 300, setup->GetMaxCellID()+1, textSizeRel, Form("%s/AllSampleADC.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true);
  }
  
  canvas2DCorr->SetLogz(0);
  // overview all pedestal means CAEN HG / HGCROC 0th sample ADC 
  PlotSimple2D( canvas2DCorr, hspectraHGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true, Form("#LT#mu_{HG}#GT = %2.2f", averagePedMeanHG));
  // overview all pedestal width CAEN HG / HGCROC 0th sample ADC 
  PlotSimple2D( canvas2DCorr, hspectraHGSigmaVsLayer,-10000, -10000, textSizeRel, Form("%s/HG_NoiseSigma.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5,  kFALSE, "colz", true, Form("#LT#sigma_{HG}#GT = %2.2f", averagePedSigHG));
  // overview all correlation different pedestal means
  PlotSimple2D( canvas2DCorr, hPedMeanHGvsLG, -10000, -10000, textSizeRel, Form("%s/PedMean_HG_LG.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true, "");

  if (typeRO == ReadOut::Type::Caen){
    // overview all pedestal means CAEN LG 
    PlotSimple2D( canvas2DCorr, hspectraLGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true, Form("#LT#mu_{LG}#GT = %2.2f", averagePedMeanLG));
    // overview all pedestal width CAEN LG 
    PlotSimple2D( canvas2DCorr, hspectraLGSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_NoiseSigma.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true, Form("#LT#sigma_{LG}#GT = %2.2f", averagePedSigLG));
  } else {
    // overview all pedestal means HGCROC waveform fit
    PlotSimple2D( canvas2DCorr, hspectraLGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/PedWave_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 5, kFALSE, "colz", true, Form("#LT#mu_{wave}#GT = %2.2f", averagePedMeanLG));
  }
  
  // *********************************************************************************************************
  // Set up ranges for multipanel plotting
  // *********************************************************************************************************
  Int_t textSizePixel = 30;
  double minADCRange = 0; 
  double maxADCRange = 275;
  if( typeRO == ReadOut::Type::Hgcroc ){
    minADCRange = 50; 
    maxADCRange = 150;
  }
  //***********************************************************************************************************
  // do single layer plotting
  //***********************************************************************************************************
  MultiCanvas panelPlot(detConf, "Pedestal");
  bool init1D = panelPlot.Initialize(1);
  MultiCanvas panelPlot2D(detConf, "Pedestal2D");
  bool init2D = panelPlot2D.Initialize(2);
  
  panelPlot.PlotNoiseWithFits(hSpectra, 0, minADCRange, maxADCRange, 1.2, 
                              Form("%s/Noise_HG",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer );
  if (typeRO == ReadOut::Type::Caen){
    panelPlot.PlotNoiseWithFits(hSpectra, 1, minADCRange, maxADCRange, 1.2, 
                              Form("%s/Noise_LG",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);    
  } else if (typeRO == ReadOut::Type::Hgcroc){
    panelPlot.PlotNoiseWithFits(hSpectra, 1, minADCRange, maxADCRange, 1.2, 
                              Form("%s/AllSampleADC",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer );
    panelPlot2D.PlotCorr2DLayer(hSpectra, 1, 0, it->second.samples+1, 0, 300, 
                                Form("%s/Waveform",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  }
  
  return true;
} // end Analyses::GetPedestal()

// ****************************************************************************
// extract toA offset from data runs
// ideally a run with lots of amplitude should be used (i.e. hadrons)
// ****************************************************************************
bool Analyses::EvaluateHGCROCToAPhases(void){
  
  std::cout<<"Evaluate HGCROC ToA Phases"<<std::endl;
  int evts=TdataIn->GetEntries();

  // initialize calib
  TcalibIn->GetEntry(0);        // use first calib object in list (there might be more)
  
  // initialize lookup-table run list
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  // intialize run infos & reset calib object to correct run number
  TdataIn->GetEntry(0);     // use first event to get infos
  Int_t runNr = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumber(runNr);
  calib.SetBeginRunTime(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  
  // Get run info object
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  
  // No need to event attempt to run on CAEN data
  if (typeRO == ReadOut::Type::Caen){
    std::cout <<"!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION this function isn't meant to run on data collected with the CAEN DT5202!\n ABORTING!" << std::endl;
    std::cout <<"!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    return false; 
  }
  
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }  
  
  Int_t minNSampleToA = 2;
  //==================================================================================
  // create additional output hist
  //==================================================================================
  if (!CreateOutputRootHistFile()) return false;
  RootOutputHist->cd();

  TH2D* hSampleTOAVsCellID       = new TH2D( "hSampleTOAvsCellID","#sample ToA; cell ID; #sample TOA",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, it->second.samples,0,it->second.samples);
  hSampleTOAVsCellID->SetDirectory(0);

  TH2D* hTOANsVsCellID       = new TH2D( "hTOANsVsCellID","ToA (ns); cell ID; ToA (ns)",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 500,-250,0);
  hTOANsVsCellID->SetDirectory(0);
  TH2D* hSampleMaxADCVsCellID       = new TH2D( "hSampleMaxADCvsCellID","#sample ToA; cell ID; #sample Max ADC",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, it->second.samples,0,it->second.samples);
  hSampleMaxADCVsCellID->SetDirectory(0);

  TH1D* hSampleTOA               = new TH1D( "hSampleTOA","#sample ToA; #sample TOA",
                                              it->second.samples,0,it->second.samples);
  hSampleTOA->SetDirectory(0);
  TH1D* hSampleMaxADC            = new TH1D( "hSampleMaxADC","#sample ToA; #sample maxADC",
                                              it->second.samples,0,it->second.samples);
  hSampleMaxADC->SetDirectory(0);
  TH1D* hSampleAboveTh           = new TH1D( "hSampleAboveTh","#sample ToA; #sample above th",
                                              it->second.samples,0,it->second.samples);
  hSampleAboveTh->SetDirectory(0);
  TH1D* hSampleDiff              = new TH1D( "hSampleDiff","#sample ToA-#sample Max ADC; #sample maxADC-#sampleMax ADC",
                                              8,-0.5,7.5);
  hSampleDiff->SetDirectory(0);
  TH1D* hSampleDiffMin           = new TH1D( "hSampleDiffMin","#sample ToA-#sample above th; #sample maxADC-#sample  above th",
                                              8,-0.5,7.5);
  hSampleDiffMin->SetDirectory(0);
  
  std::vector<std::array<std::array<TH2D*, 5>, 2>> h2DToAvsADC(setup->GetNMaxROUnit()+1);
  std::vector<std::array<std::array<TProfile*, 5>, 2>> hToAvsADC(setup->GetNMaxROUnit()+1);
  std::vector<std::array<std::array<TH2D*, 5>, 2>> h2DWaveFormHalfAsic(setup->GetNMaxROUnit()+1);
  std::vector<std::array<std::array<TProfile*, 5>, 2>> hWaveFormHalfAsic(setup->GetNMaxROUnit()+1);
  std::vector<std::array<TH2D*, 2>> h2DToAvsnSample(setup->GetNMaxROUnit()+1);

  std::vector<std::array<TH2D*, 2>> h2DWaveFormHalfAsicAll(setup->GetNMaxROUnit()+1);
  std::vector<std::array<TProfile*, 2>> hWaveFormHalfAsicAll(setup->GetNMaxROUnit()+1);
  
  for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
    for (int h = 0; h< 2; h++){
      h2DToAvsnSample[ro][h]    = new TH2D(Form("h2DTOASample_Asic_%d_Half_%d",ro,h),
                                            Form("Sample vs TOA %d %d; TOA (arb. units); #sample",ro,h), 1024/8,0,1024,it->second.samples,0,it->second.samples);
      hWaveFormHalfAsicAll[ro][h]    = new TProfile(Form("WaveForm_Asic_%d_Half_%d",ro,h),
                                        Form("ADC-TOA correlation %d %d;  t (ns) ; ADC (arb. units)",ro,h),550,-50,500);
      h2DWaveFormHalfAsicAll[ro][h]  = new TH2D(Form("h2DWaveForm_Asic_%d_Half_%d",ro,h),
                                        Form("2D ADC vs TOA %d %d;  t (ns) ; ADC (arb. units)",ro,h), 
                                        550,-50,500, 1044/4, -20, 1024);
      h2DToAvsnSample[ro][h]->SetDirectory(0);
      hWaveFormHalfAsicAll[ro][h]->SetDirectory(0);
      h2DWaveFormHalfAsicAll[ro][h]->SetDirectory(0);
      
      for (int p = 0; p< 5; p++){
        hToAvsADC[ro][h][p]    = new TProfile(Form("ADCTOA_Asic_%d_Half_%d_NToASample_%d",ro,h,minNSampleToA+p),
                                          Form("ADC-TOA correlation %d %d %d; TOA (arb. units); ADC (arb. units)",ro,h,minNSampleToA+p),1024/4,0,1024, "");
        h2DToAvsADC[ro][h][p]  = new TH2D(Form("h2DADCTOA_Asic_%d_Half_%d_NToASample_%d",ro,h,minNSampleToA+p),
                                      Form("2D ADC vs TOA %d %d %d; TOA (arb. units); ADC (arb. units)",ro,h, minNSampleToA+p), 1024/4,0,1024,1124/4,-100,1024);
        
        hWaveFormHalfAsic[ro][h][p]    = new TProfile(Form("WaveForm_Asic_%d_Half_%d_NToASample_%d",ro,h,minNSampleToA+p),
                                          Form("ADC-TOA correlation %d %d %d;  t (ns) ; ADC (arb. units)",ro,h,minNSampleToA+p),550,-50,500);
        h2DWaveFormHalfAsic[ro][h][p]  = new TH2D(Form("h2DWaveForm_Asic_%d_Half_%d_NToASample_%d",ro,h,minNSampleToA+p),
                                          Form("2D ADC vs TOA %d %d %d;  t (ns) ; ADC (arb. units)",ro,h,minNSampleToA+p), 
                                          550,-50,500, 1044/4, -20, 1024);
        hToAvsADC[ro][h][p]->SetDirectory(0);
        h2DToAvsADC[ro][h][p]->SetDirectory(0);
        hWaveFormHalfAsic[ro][h][p]->SetDirectory(0);
        h2DWaveFormHalfAsic[ro][h][p]->SetDirectory(0);
      }
    }
  }
  
  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");  
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  
  //==================================================================================
  // setup waveform builder for HGCROC data
  //==================================================================================
  waveform_fit_base *waveform_builder = nullptr;
  if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101){
    waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
  } else {
    waveform_builder = new max_sample_fit();
  }
  
  //==================================================================================
  // process events from tree
  //==================================================================================
  for(int i=0; i<evts && i < maxEvents ; i++){
    if (i%5000 == 0&& i > 0 && debug > 0) std::cout << "Reading " <<  i << "/" << evts << " events"<< std::endl;
    TdataIn->GetEntry(i); 
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++    
    for(int j=0; j<event.GetNTiles(); j++){
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      // histo filling for HGCROC specific things & resetting of ped
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++        
      Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
      int cellID = aTile->GetCellID();
      
      // get pedestal values from calib object
      double ped    = calib.GetPedestalMeanL(cellID);
      double pedErr = calib.GetPedestalSigL(cellID);
      if (ped == -1000){
        ped     = calib.GetPedestalMeanH(cellID);
        pedErr  = calib.GetPedestalSigH(cellID);
        if (ped == -1000){
          ped     = aTile->GetPedestal();
          pedErr  = 5;
        }
      }
      // reevaluate waveform
      waveform_builder->set_waveform(aTile->GetADCWaveform());
      waveform_builder->fit_with_average_ped(ped);
      aTile->SetIntegratedADC(waveform_builder->get_E());
      aTile->SetPedestal(waveform_builder->get_pedestal());
      
      // obtain integrated tile quantities for histo filling
      double adc      = aTile->GetIntegratedADC();
      double toa      = aTile->GetRawTOA();
      bool hasTOA     = false;
      // check if we have a toa
      if (toa > 0)
        hasTOA        = true;

      Int_t nSampTOA  = aTile->GetFirstTOASample();        
      double toaNs      = (double)aTile->GetLinearizedRawTOA()*aTile->GetTOATimeResolution();
      
      Int_t nMaxADC   = aTile->GetMaxSampleADC();
      Int_t nADCFirst = aTile->GetFirstSampleAboveTh();
      Int_t nDiffFirstT= nSampTOA-nADCFirst;
      Int_t nDiffFirstM= nMaxADC-nADCFirst;
      Int_t nDiffMaxT  = nMaxADC-nSampTOA;
      Int_t nOffEmpty  = 2;
      
      if (hasTOA){
        hSampleTOA->Fill(nSampTOA);
        hSampleTOAVsCellID->Fill(cellID,nSampTOA);
      }
      if (adc > ped+2*pedErr){
        hSampleMaxADC->Fill(nMaxADC);
        hSampleMaxADCVsCellID->Fill(cellID,nMaxADC);
        hSampleAboveTh->Fill(nADCFirst);
      }
      
      if (hasTOA && adc > ped+2*pedErr){
        hSampleDiff->Fill(nSampTOA-nMaxADC);
        hSampleDiffMin->Fill(nSampTOA-nADCFirst);
      }
      
      Int_t asic      = setup->GetROunit(cellID);
      Int_t roCh      = setup->GetROchannel(cellID);

      if (hasTOA){
        hTOANsVsCellID->Fill(cellID,toaNs);
        
        // fill overview hists for half asics
        h2DToAvsnSample[asic][int(roCh/36)]->Fill(toa, nSampTOA);
        for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
          double timetemp = ((k+nOffEmpty)*1024 + (double)aTile->GetLinearizedRawTOA())*aTile->GetTOATimeResolution() ;
          hWaveFormHalfAsicAll[asic][int(roCh/36)]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
          h2DWaveFormHalfAsicAll[asic][int(roCh/36)]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
        }          
        
        int binSample = nSampTOA-minNSampleToA;
        if (!(nSampTOA > minNSampleToA-1 && nSampTOA < minNSampleToA+5)) continue;
        hToAvsADC[asic][int(roCh/36)][binSample]->Fill(toa, adc);
        h2DToAvsADC[asic][int(roCh/36)][binSample]->Fill(toa, adc);
        for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
          double timetemp = ((k+nOffEmpty)*1024 + (double)aTile->GetLinearizedRawTOA())*aTile->GetTOATimeResolution() ;
          hWaveFormHalfAsic[asic][int(roCh/36)][binSample]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
          h2DWaveFormHalfAsic[asic][int(roCh/36)][binSample]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
        }          
      }        
    }
  }
  RootInput->Close();
  //==================================================================================
  // Setup general plotting infos
  //==================================================================================    
  TString outputDirPlots = GetPlotOutputDir();
  Double_t textSizeRel = 0.035;

  gSystem->Exec("mkdir -p "+outputDirPlots);
  StyleSettingsBasics("pdf");
  SetPlotStyle();  
  
  //==================================================================================
  // Create Summary plots
  //==================================================================================    
  TCanvas* canvas2DSigQA = new TCanvas("canvas2DSigQA","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas2DSigQA, 0.08, 0.13, 0.045, 0.07);

  PlotSimple2D( canvas2DSigQA, hSampleTOAVsCellID, (double)it->second.samples,setup->GetMaxCellID()+1, textSizeRel, Form("%s/SampleTOAvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DSigQA, hSampleMaxADCVsCellID, (double)it->second.samples, setup->GetMaxCellID()+1, textSizeRel, Form("%s/SampleMaxADCvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);

  PlotSimple2D( canvas2DSigQA, hTOANsVsCellID, -10000, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOANsvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  
  canvas2DSigQA->SetLogz(1);
  
  Int_t diffBins = 4;
    
  for (int p = 0; p< 5; p++){
    std::cout << "************************************************" << std::endl;
    std::cout << "TOA offset estimate: " << std::endl; 
    std::cout << "nSample ToA: " << p+minNSampleToA << std::endl; 
    std::cout << "nCells in sample: " << hSampleTOA->GetBinContent(hSampleTOA->FindBin(p+minNSampleToA+0.001)) << std::endl;
    std::cout << "************************************************" << std::endl;
    std::cout << "# ASIC\tHalf\tOffset" << std::endl;
    TString outputDirNameToa=Form("%s/nToA_%d",outputDirPlots.Data(), p+minNSampleToA);
    gSystem->Exec("mkdir -p "+outputDirNameToa);
    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
      for (int h = 0; h< 2; h++){ 
        
        Double_t largestDiff = 0.;
        Int_t bin         = 1;
        for (Int_t b = 1; b < hToAvsADC[ro][h][p]->GetNbinsX(); b++){
          Int_t maxBin  = (b+diffBins);
          if (maxBin > hToAvsADC[ro][h][p]->GetNbinsX()){
            maxBin      = maxBin-hToAvsADC[ro][h][p]->GetNbinsX();
          }
          Double_t diff = hToAvsADC[ro][h][p]->GetBinContent(maxBin) - hToAvsADC[ro][h][p]->GetBinContent(b);
          if (largestDiff < diff){
            largestDiff = diff;
            bin         = b;
          }
        }
        Int_t centerbin = bin+Int_t(diffBins/2);
        if (centerbin > (hToAvsADC[ro][h][p]->GetNbinsX()-diffBins/2))
          centerbin     = centerbin-(hToAvsADC[ro][h][p]->GetNbinsX()-diffBins/2);
        
        Int_t offset = (Int_t)(hToAvsADC[ro][h][p]->GetBinCenter(centerbin));
        std::cout << ro <<"\t" <<h << "\t" << offset << std::endl;
        
        Plot2DWithProfile( canvas2DSigQA, h2DToAvsADC[ro][h][p], hToAvsADC[ro][h][p], -10000, -10000, textSizeRel,
                          Form("%s/ToAvsADC_Asic_%d_Half_%d_NToASample_%d.%s", outputDirNameToa.Data(), ro, h,p+minNSampleToA, plotSuffix.Data()), 
                          it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d,  nSample ToA: %d",ro,h, p+minNSampleToA), offset);
        
        h2DWaveFormHalfAsic[ro][h][p]->GetXaxis()->SetRangeUser(-25, (it->second.samples)*25);
        Plot2DWithProfile( canvas2DSigQA, h2DWaveFormHalfAsic[ro][h][p], hWaveFormHalfAsic[ro][h][p], -10000, -10000, textSizeRel,
                          Form("%s/Waveform_Asic_%d_Half_%d_NToASample_%d.%s", outputDirNameToa.Data(), ro, h, p+minNSampleToA, plotSuffix.Data()), 
                          it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d, nSample ToA: %d",ro,h, p+minNSampleToA), -1);
      }
    }
  }
  
  for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
    for (int h = 0; h< 2; h++){      
        PlotSimple2D( canvas2DSigQA, h2DToAvsnSample[ro][h],(double)it->second.samples, -10000, textSizeRel,
                          Form("%s/ToaVsNSample_Asic_%d_Half_%d.%s", outputDirPlots.Data(), ro, h, plotSuffix.Data()), 
                          it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d",ro,h));
        h2DWaveFormHalfAsicAll[ro][h]->GetXaxis()->SetRangeUser(-25, (it->second.samples)*25);
        Plot2DWithProfile( canvas2DSigQA, h2DWaveFormHalfAsicAll[ro][h], hWaveFormHalfAsicAll[ro][h], -10000, -10000, textSizeRel,
                          Form("%s/Waveform_Asic_%d_Half_%d.%s", outputDirPlots.Data(), ro, h, plotSuffix.Data()), 
                          it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d",ro,h), -1);
    }
  }

  TCanvas* canvas1DSimple = new TCanvas("canvas1DSimple","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas1DSimple, 0.08, 0.03, 0.03, 0.07);

  PlotSimple1D(canvas1DSimple, hSampleTOA, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleToA.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
  PlotSimple1D(canvas1DSimple, hSampleMaxADC, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleMaxADC.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
  PlotSimple1D(canvas1DSimple, hSampleAboveTh, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleAboveTh.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
  PlotSimple1D(canvas1DSimple, hSampleDiff, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleDiff.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
  PlotSimple1D(canvas1DSimple, hSampleDiffMin, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleDiffMin.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
  
  //=====================================================================
  // Write output histograms
  //=====================================================================
  RootOutputHist->cd();
    hSampleTOA->Write();
    hSampleMaxADC->Write();
    hSampleAboveTh->Write();
    hSampleDiff->Write();
    hSampleDiffMin->Write();
    hSampleTOAVsCellID->Write();
    hTOANsVsCellID->Write();
    hSampleMaxADCVsCellID->Write();

    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
      for (int h = 0; h< 2; h++){
        h2DToAvsnSample[ro][h]->Write();
        h2DWaveFormHalfAsicAll[ro][h]->Write();
        hWaveFormHalfAsicAll[ro][h]->Write();
        for (int p = 0; p< 5; p++){
          hToAvsADC[ro][h][p]->Write();
          h2DToAvsADC[ro][h][p]->Write();
          h2DWaveFormHalfAsic[ro][h][p]->Write();
          hWaveFormHalfAsic[ro][h][p]->Write();
        }
      }
    }
  RootOutputHist->Close();
  
  return true;
} // end Analyses::EvaluateHGCROCToAPhases()


// ****************************************************************************
// extract pedestral from dedicated data run, no other data in run 
// ****************************************************************************
bool Analyses::TransferCalib(void){
  std::cout<<"Transfer calib"<<std::endl;
  int evts=TdataIn->GetEntries();

  // initialize lookup-table run list
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  std::map<int,TileSpectra> hSpectra;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int,TileSpectra> hSpectraTrigg;
  std::map<int, TileSpectra>::iterator ithSpectraTrigg;

  
  // initialize calib
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  // add ToA offsets for half asics to calib objects if available
  if (ExternalToACalibOffSetFile.CompareTo("") != 0 ){
    calib.ReadExternalToAOffsets(ExternalToACalibOffSetFile,debug);
  }
  std::map<int,short> bcmap;
  std::map<int,short>::iterator bcmapIte;
  if (CalcBadChannel == 1)
    bcmap = ReadExternalBadChannelMap();
  
  // intialize run infos & reset calib object to correct run number
  TdataIn->GetEntry(0);     // use first event to get infos
  int runNr             = event.GetRunNumber();
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  ReadOut::Type typeRO  = event.GetROtype();
  double VopE            = event.GetVop();
  double VopRL           = it->second.vop;
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumber(runNr);
  calib.SetBeginRunTime(event.GetBeginRunTimeAlt());
  if (VopE != calib.GetVop() || VopRL != calib.GetVop()){
    std::cout << "Calibration applied and current run have different Vop: \n \t - calib: "  << calib.GetVop() << "\n \t- current: " << VopRL << "\n \t\t RESETTING to current run Vop & Vov!!" << std::endl;
    calib.SetVop(VopRL);
    calib.SetVov(VopRL-it->second.vbr);
  }
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  

  
  // Find detector config
  DetConf::Type detConf = setup->GetDetectorConfig();
  if (it->second.detector == "FoCal-H" || (it->second.detector).Contains("FoCal"))
    detConf = DetConf::Type::FocalH; 

  //==================================================================================
  // create additional output hist 
  //==================================================================================
  if (!CreateOutputRootHistFile()) return false;

  int maxChanneTransferCaliblPerLayer       = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod           = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);

  // HGCROC specific histo creation
  TH2D* hspectraADCvsCellID         = nullptr;
  TH2D* hspectraADCPedvsCellID      = nullptr;
  TH2D* hHighestADCAbovePedVsLayer  = nullptr;
  TH2D* hspectraTOTvsCellID   =nullptr;
  TH2D* hspectraTOAvsCellID   =nullptr;   
  TH2D* hSampleTOAVsCellID    =nullptr;
  TH1D* hSampleTOA            =nullptr;   
  TH2D* hTOANsVsCellID        =nullptr;   
  TH2D* hTOACorrNsVsCellID    =nullptr;   
  TH2D* hNCellsWTOAVsTotADC   =nullptr;
  TH2D* hNCellsWmADCVsTotADC  =nullptr;        
  // plot setup per half asic for ToA 
  std::vector<std::array<TH2D*, 2>> h2DToAvsnSample(setup->GetNMaxROUnit()+1);
  std::vector<std::array<TH2D*, 2>> h2DWaveFormHalfAsicAll(setup->GetNMaxROUnit()+1);
  std::vector<std::array<TProfile*, 2>> hWaveFormHalfAsicAll(setup->GetNMaxROUnit()+1);
  
  // only create these if we have an HGCROC data type as input
  if (typeRO == ReadOut::Type::Hgcroc){
    hspectraADCvsCellID      = new TH2D( "hspectraADCvsCellID","ADC spectrums CellID; cell ID; ADC (arb. units) ",
                                              setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 1024,0,1024);
    hspectraADCvsCellID->SetDirectory(0);
    
    hspectraADCPedvsCellID      = new TH2D( "hspectraADCPedvsCellID","Pedestal ADC spectrums CellID; cell ID; ADC (arb. units) ",
                                              setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 1024,0,1024);
    hspectraADCPedvsCellID->SetDirectory(0);
    
    hHighestADCAbovePedVsLayer   = new TH2D( "hHighestEAbovePedVsLayer","Highest ADC above PED; layer; brd channel; #Sigma(ADC) (arb. units) ",
                                              setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChanneTransferCaliblPerLayer, -0.5, maxChanneTransferCaliblPerLayer-0.5);
    hHighestADCAbovePedVsLayer->SetDirectory(0);
    hHighestADCAbovePedVsLayer->Sumw2();
    hspectraTOTvsCellID      = new TH2D( "hspectraTOTvsCellID","TOT spectrums CellID; cell ID; TOT (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4096,0,4096);
    hspectraTOTvsCellID->SetDirectory(0);
    hspectraTOAvsCellID      = new TH2D( "hspectraTOAvsCellID","TOA spectrums CellID; cell ID; TOA (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 1024,0,1024);
    hspectraTOAvsCellID->SetDirectory(0);
    hSampleTOAVsCellID       = new TH2D( "hSampleTOAvsCellID","#sample ToA; cell ID; #sample TOA",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, it->second.samples,0,it->second.samples);
    hSampleTOAVsCellID->SetDirectory(0);
    hSampleTOA                = new TH1D( "hSampleTOA","#sample ToA; #sample TOA",
                                              it->second.samples,0,it->second.samples);
    hSampleTOA->SetDirectory(0);
    hTOANsVsCellID            = new TH2D( "hTOANsVsCellID","ToA (ns); cell ID; ToA (ns)",
                                      setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 500,-250,0);
    hTOANsVsCellID->SetDirectory(0);
    hTOACorrNsVsCellID        = new TH2D( "hTOACorrNsVsCellID","ToA (ns); cell ID; ToA (ns)",
                                      setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 500,-250,0);
    hTOACorrNsVsCellID->SetDirectory(0);
    
    hNCellsWTOAVsTotADC          = new TH2D( "hNCellsWTOAVsTotADC","NCells above TOA vs tot ADC; NCells above TOA; #Sigma(ADC) (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 5000,0,10000);
    hNCellsWTOAVsTotADC->SetDirectory(0);
    hNCellsWmADCVsTotADC          = new TH2D( "hNCellsWmADCVsTotADC","NCells w. ADC > 10 vs tot ADC; NCells above min ADC; #Sigma(ADC) (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 5000,0,10000);
    hNCellsWmADCVsTotADC->SetDirectory(0);

    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
      for (int h = 0; h< 2; h++){
        h2DToAvsnSample[ro][h]    = new TH2D(Form("h2DTOASample_Asic_%d_Half_%d",ro,h),
                                              Form("Sample vs TOA %d %d; TOA (arb. units); #sample",ro,h), 1024/8,0,1024,it->second.samples,0,it->second.samples);
        h2DToAvsnSample[ro][h]->SetDirectory(0);
        hWaveFormHalfAsicAll[ro][h]    = new TProfile(Form("WaveForm_Asic_%d_Half_%d",ro,h),
                                          Form("ADC-TOA correlation %d %d;  t (ns) ; ADC (arb. units)",ro,h),550,-50,500);
        hWaveFormHalfAsicAll[ro][h]->SetDirectory(0);
        h2DWaveFormHalfAsicAll[ro][h]  = new TH2D(Form("h2DWaveForm_Asic_%d_Half_%d",ro,h),
                                          Form("2D ADC vs TOA %d %d;  t (ns) ; ADC (arb. units)",ro,h), 
                                            550,-50,500, 1044/4, -20, 1024);      
        h2DWaveFormHalfAsicAll[ro][h]->SetDirectory(0);
      }
    }
  } 
  
  RootOutputHist->mkdir("IndividualCells");
  if(typeRO == ReadOut::Type::Hgcroc) RootOutputHist->mkdir("IndividualCellsTrigg");
  if(typeRO == ReadOut::Type::Caen) RootOutputHist->mkdir("IndividualCellsRejected");
  RootOutputHist->cd("IndividualCells");
  
  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");  
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  
  if (EventCleanup == 1){
    std::cout << "==============================================================================" << std::endl;
    std::cout << "==============================================================================" << std::endl;
    if (calib.GetAverageScaleHigh() != -10000 ){
      std::cout << "resetting rejection thresholds with average HG Scale" << std::endl;
      cleanupLGTh   =  ((calib.GetAverageScaleHigh()-calib.GetAverageLGHGCorrOff())/calib.GetAverageLGHGCorr() )* 2.5;
      cleanupHGTh   =  calib.GetAverageScaleHigh()*1.5;
    }
    std::cout << "Thresholds for rejections: \t LG: " << cleanupLGTh << "\t HG: " << cleanupHGTh << std::endl;
    std::cout << "==============================================================================" << std::endl;
    std::cout << "==============================================================================" << std::endl;
  }
  
  //==================================================================================
  // setup waveform builder for HGCROC data
  //==================================================================================
  waveform_fit_base *waveform_builder = nullptr;
  if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101){
    waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
  } else {
    waveform_builder = new max_sample_fit();
  }
  double minNSigma = 5;
  int nCellsAboveTOA  = 0;
  int nCellsAboveMADC = 0;
  double totADCs      = 0.;
  int rejectedEvents  = 0;
  //==================================================================================
  // process events from tree:
  // - fill spectra plots for cross checking
  // - HGCROC data: 
  //     * set pedestal values from externally processed data
  //     * reevaluate waveform fits
  //     * plot waveforms
  //==================================================================================
  for(int i=0; i<evts && i < maxEvents ; i++){
    if (i%5000 == 0&& i > 0 && debug > 0) std::cout << "Reading " <<  i << "/" << evts << " events"<< std::endl;
    if (debug > 2 && typeRO == ReadOut::Type::Hgcroc){
      std::cout << "************************************* NEW EVENT " << i << "  *********************************" << std::endl;
    }
    TdataIn->GetEntry(i);
   
    bool bREvent = false;
    if (EventCleanup == 1){
      if (!event.CheckEventIntegrity(calib, cleanupLGTh, cleanupHGTh)){
        rejectedEvents++;
        bREvent = true;
        // continue;
      }
    }
    
    // initialize counters per event
    nCellsAboveTOA  = 0;
    nCellsAboveMADC = 0;
    totADCs         = 0.;
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    for(int j=0; j<event.GetNTiles(); j++){
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // histo filling for CAEN specific things
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        ithSpectra      = hSpectra.find(aTile->GetCellID());
        ithSpectraTrigg = hSpectraTrigg.find(aTile->GetCellID());
        double hgCorr = aTile->GetADCHigh()-calib.GetPedestalMeanH(aTile->GetCellID());
        double lgCorr = aTile->GetADCLow()-calib.GetPedestalMeanL(aTile->GetCellID());
        // fill spectra histos
        if (!bREvent){
          if(ithSpectra!=hSpectra.end()){
            ithSpectra->second.FillExtCAEN(lgCorr,hgCorr, 0., 0.);
          } else {
            RootOutputHist->cd("IndividualCells");
            hSpectra[aTile->GetCellID()]=TileSpectra("All",2,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectra[aTile->GetCellID()].FillExtCAEN(lgCorr,hgCorr, 0., 0.);
            RootOutput->cd();
          }
        } else {
          if(ithSpectraTrigg!=hSpectraTrigg.end()){
            ithSpectraTrigg->second.FillExtCAEN(lgCorr,hgCorr, 0., 0.);
          } else {
            RootOutputHist->cd("IndividualCellsRejected");
            hSpectraTrigg[aTile->GetCellID()]=TileSpectra("Rejected",2,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraTrigg[aTile->GetCellID()].FillExtCAEN(lgCorr,hgCorr, 0., 0.);
            RootOutput->cd();
          }
        }
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      // histo filling for HGCROC specific things & resetting of ped
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      } else if (typeRO == ReadOut::Type::Hgcroc) {
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        int cellID    = aTile->GetCellID();
        ithSpectra=hSpectra.find(cellID);
        ithSpectraTrigg=hSpectraTrigg.find(cellID);
        
        // get pedestal values from calib object
        double ped = calib.GetPedestalMeanL(cellID); // ped based on waveform fit
        if (ped == -1000){
          ped = calib.GetPedestalMeanH(cellID);      // ped based on first sample fit
          if (ped == -1000){
            ped = aTile->GetPedestal();              // event-by-event first sample
          }
        }
        if (ped < 0 || ped > 300)
          std::cout << "WARNING: pedestal value for cellID " << cellID << " is " << ped << "\t" << calib.GetPedestalMeanH(cellID) << "\t" <<calib.GetPedestalMeanL(cellID) << " which is outside the expected range. Please check your calibration!" << std::endl;


        // reevaluate waveform
        waveform_builder->set_waveform(aTile->GetADCWaveform());
        waveform_builder->fit_with_average_ped(ped);
        aTile->SetIntegratedADC(waveform_builder->get_E());
        aTile->SetPedestal(waveform_builder->get_pedestal());
        
        // obtain integrated tile quantities for histo filling
        int layer     = setup->GetLayer(cellID);
        int chInLayer = setup->GetChannelInLayerFull(cellID, detConf);
        double adc = aTile->GetIntegratedADC();
        double tot = aTile->GetRawTOT();
        double toa = aTile->GetRawTOA();
        bool hasTOA     = false;
        bool hasTOT     = false;
        
        // check if we have a toa
        if (toa > 0)
          hasTOA        = true;
        // check if we have a tot
        if (tot > 0)
          hasTOT        = true;
        // obtain toa shift corrected values
        Int_t nSampTOA  = aTile->GetFirstTOASample();        
        double toaNs      = (double)aTile->GetLinearizedRawTOA()*aTile->GetTOATimeResolution();
        double toaCorrNs  = toaNs;
        Int_t nOffEmpty   = 2;
        if (calib.GetToAOff(cellID) != -1000.){
          // correct ToA sample and return correct nSampleTOA
          nSampTOA      = aTile->SetCorrectedTOA(calib.GetToAOff(cellID)); 
          toaCorrNs     = (double)(aTile->GetCorrectedTOA())*aTile->GetTOATimeResolution();;
        }
        totADCs         = totADCs+adc;
        if (adc > 10)
          nCellsAboveMADC++; 
        if (toa > 0)
          nCellsAboveTOA++;
        
        hspectraADCvsCellID->Fill(cellID,adc);
        hspectraADCPedvsCellID->Fill(cellID,aTile->GetPedestal());
        if(hasTOT)  hspectraTOTvsCellID->Fill(cellID,tot);
        
        Int_t asic      = setup->GetROunit(cellID);
        Int_t roCh      = setup->GetROchannel(cellID);
        if (hasTOA){
          hspectraTOAvsCellID->Fill(cellID,toa);
          hSampleTOAVsCellID->Fill(cellID,nSampTOA);
          hSampleTOA->Fill(nSampTOA);
          hTOANsVsCellID->Fill(cellID,toaNs);
          hTOACorrNsVsCellID->Fill(cellID,toaCorrNs);
          // fill overview hists for half asics
          h2DToAvsnSample[asic][int(roCh/36)]->Fill(toa, nSampTOA);
          for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
            double timetemp = ((k+nOffEmpty)*1024 + (double)aTile->GetCorrectedTOA())*aTile->GetTOATimeResolution() ;
            hWaveFormHalfAsicAll[asic][int(roCh/36)]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
            h2DWaveFormHalfAsicAll[asic][int(roCh/36)]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
          }          
        }        
        
        // single tile debug info print
        if (debug > 10 ){
          aTile->PrintWaveFormDebugInfo(calib.GetPedestalMeanH(cellID), calib.GetPedestalMeanL(cellID), calib.GetPedestalSigL(cellID));
        }
        // fill spectra histos
        if(ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
          ithSpectra->second.FillWaveform(aTile->GetADCWaveform(),0);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[cellID]=TileSpectra("All",2,cellID,calib.GetTileCalib(cellID),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[cellID].FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
          hSpectra[cellID].FillWaveform(aTile->GetADCWaveform(),0);
          RootOutput->cd();
        }
        // Select only signals with a TOA (cleanup )      
        if (hasTOA){      
            hHighestADCAbovePedVsLayer->Fill(layer,chInLayer, adc);
          
          if(ithSpectraTrigg!=hSpectraTrigg.end()){
            ithSpectraTrigg->second.FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
            ithSpectraTrigg->second.FillWaveform(aTile->GetADCWaveform(),0);
          } else {
            RootOutputHist->cd("IndividualCellsTrigg");
            hSpectraTrigg[cellID]=TileSpectra("signal",2,cellID,calib.GetTileCalib(cellID),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraTrigg[cellID].FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
            hSpectraTrigg[cellID].FillWaveform(aTile->GetADCWaveform(),0);
            RootOutput->cd();
          }
        }
      }
    }
    // summary plot filling HGCROC
    if (typeRO == ReadOut::Type::Hgcroc) {
      hNCellsWmADCVsTotADC->Fill(nCellsAboveMADC, totADCs);
      hNCellsWTOAVsTotADC->Fill(nCellsAboveTOA, totADCs);
    }
    RootOutput->cd();
    // fill tree
    if (!bREvent) TdataOut->Fill();
  }
  // write tree
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();

  if (EventCleanup == 1){
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << rejectedEvents<< "\t/" << maxEvents  << " rejected CAEN events due to corrupted data for single channels!"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
  }
  //==================================================================================
  // Setup general plotting infos
  //==================================================================================  
  TString outputDirPlots = GetPlotOutputDir();
  Double_t textSizeRel = 0.035;

  if (CalcBadChannel > 0 || ExtPlot > 0) {
    gSystem->Exec("mkdir -p "+outputDirPlots);
    StyleSettingsBasics("pdf");
    SetPlotStyle();  
  }
  
  //==================================================================================
  // Internal evaluation for bad channels or application of external bad channel map
  //==================================================================================
  if (CalcBadChannel > 0 ){
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Create monitoring histos for BC extraction
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    int maxChannelPerLayer             = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
    int maxChannelPerLayerSingleMod    = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);

    // monitoring applied pedestals
    TH1D* hBCvsCellID      = new TH1D( "hBC_vsCellID","Bad Channel vs CellID ; cell ID; BC flag ",
                                              setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hBCvsCellID->SetDirectory(0);
    TH2D* hBCVsLayer   = new TH2D( "hBCVsLayer","Bad Channel Map; layer; brd channel; BC flag  ",
                                              setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
    hBCVsLayer->SetDirectory(0);

    int currCells = 0;
    if ( debug > 0 && CalcBadChannel == 2)
      std::cout << "============================== starting bad channel extraction" << std::endl;
    if ( debug > 0 && CalcBadChannel == 1)
      std::cout << "============================== setting bad channel according to external map" << std::endl;
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // evaluate each tile spectrum & set BC flag
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
      if (currCells%20 == 0 && currCells > 0 && debug > 0)
        std::cout << "============================== cell " <<  currCells << " / " << hSpectra.size() << " cells" << std::endl;
      currCells++;
      short bc   = 3;
      // evaluate bad channel map internally
      if (CalcBadChannel == 2){
        bc        = ithSpectra->second.DetermineBadChannel();
      // apply external bad channel map
      } else if (CalcBadChannel == 1 && bcmap.size() > 0 ) {
        bcmapIte  = bcmap.find(ithSpectra->second.GetCellID());
        if(bcmapIte!=bcmap.end())
          bc        = bcmapIte->second;
        else 
          bc        = 3;
      } 
      
      long cellID   = ithSpectra->second.GetCellID();
      if (CalcBadChannel == 1)
        ithSpectra->second.SetBadChannelInCalib(bc);
      
      // initializing pedestal fits from calib file
      ithSpectra->second.InitializeNoiseFitsFromCalib();
      
      // histo filling
      int layer     = setup->GetLayer(cellID);
      int chInLayer = setup->GetChannelInLayerFull(cellID,detConf);
      if (debug > 0 && bc > -1 && bc < 3)
        std::cout << "\t" << cellID << "\t" << layer << "\t" << setup->GetRow(cellID) << "\t" << setup->GetColumn(cellID)<< "\t" << setup->GetModule(cellID) << " - quality flag: " << bc << "\t" << calib.GetBadChannel(cellID) << "\t ped H: " << calib.GetPedestalMeanH(cellID) << "\t ped L: " << calib.GetPedestalMeanL(cellID)<< std::endl;

      hBCvsCellID->SetBinContent(hBCvsCellID->FindBin(cellID), calib.GetBadChannel(cellID));
      int bin2D     = hBCVsLayer->FindBin(layer,chInLayer);
      hBCVsLayer->SetBinContent(bin2D, calib.GetBadChannel(cellID));
      
      if (bc < 2 && typeRO == ReadOut::Type::Hgcroc){
        hHighestADCAbovePedVsLayer->SetBinContent(bin2D, 0);
      }
    }
    hBCvsCellID->Write();
    hBCVsLayer->Write();

    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Create canvases for channel overview plotting
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Get run info object
    // create directory for plot output
  
    TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
    DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);

    canvas2DCorr->SetLogz(0);
    
    PlotSimple2DZRange( canvas2DCorr, hBCVsLayer, -10000, -10000, -0.1, 3.1, textSizeRel, Form("%s/BadChannelMap.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "colz", true);    
    calib.SetBCCalib(true);
  }
  
  //==================================================================================
  // write calib output to root-tree output file
  //==================================================================================  
  RootOutput->cd();
  // print calib file to text file
  std::cout<<"What is the value? <ped mean high>: "<<calib.GetAveragePedestalMeanHigh() << "\t good channels: " << calib.GetNumberOfChannelsWithBCflag(3) <<std::endl;
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }
  // write calib output to 
  TcalibOut->Fill();
  TcalibOut->Write();
  // close file
  RootOutput->Close();

  //==================================================================================
  // write histo output to file as cross check
  //==================================================================================    
  RootOutputHist->cd();
  if (typeRO == ReadOut::Type::Hgcroc){
    hSampleTOA->Write();
    hSampleTOAVsCellID->Write();
    hTOANsVsCellID->Write();
    hTOACorrNsVsCellID->Write();
    hspectraADCvsCellID->Write();
    hspectraADCPedvsCellID->Write();
    hspectraTOTvsCellID->Write();
    hspectraTOAvsCellID->Write();
    hHighestADCAbovePedVsLayer->Write();
    hNCellsWmADCVsTotADC->Write();
    hNCellsWTOAVsTotADC->Write();
    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
      for (int h = 0; h< 2; h++){
        h2DToAvsnSample[ro][h]->Write();
        h2DWaveFormHalfAsicAll[ro][h]->Write();
        hWaveFormHalfAsicAll[ro][h]->Write();
      }
    }
  }
  // save individual cell spectra
  RootOutputHist->cd("IndividualCells");
  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
    ithSpectra->second.WriteExt(true);
  }
  if (typeRO == ReadOut::Type::Hgcroc){
    RootOutputHist->cd("IndividualCellsTrigg");
    for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){
      ithSpectraTrigg->second.WriteExt(true);
    }
  } else if (EventCleanup) {
    RootOutputHist->cd("IndividualCellsRejected");
    for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){
      ithSpectraTrigg->second.WriteExt(true);
    }
  }
  // close root histo output file
  RootOutputHist->Close();
  // close root input file
  RootInput->Close();
  
  //==================================================================================
  // Create plots in case extended plotting is enabled for waveforms
  //==================================================================================
  if (ExtPlot > 0){
    if (typeRO == ReadOut::Type::Hgcroc){
      TCanvas* canvas2DSigQA = new TCanvas("canvas2DSigQA","",0,0,1450,1300);  // gives the page size
      DefaultCanvasSettings( canvas2DSigQA, 0.08, 0.13, 0.045, 0.07);
      
      PlotSimple2D( canvas2DSigQA, hTOANsVsCellID, -10000, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOANsvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
      PlotSimple2D( canvas2DSigQA, hTOACorrNsVsCellID, -10000, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOACorrNsvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
      PlotSimple2D( canvas2DSigQA, hSampleTOAVsCellID, (double)it->second.samples,setup->GetMaxCellID()+1, textSizeRel, Form("%s/SampleTOAvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);

      PlotSimple2D( canvas2DSigQA, hspectraTOTvsCellID, 4096, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOTvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
      PlotSimple2D( canvas2DSigQA, hspectraTOAvsCellID, 1024, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOAvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
      PlotSimple2D( canvas2DSigQA, hspectraADCvsCellID,  1024, setup->GetMaxCellID()+1, textSizeRel, Form("%s/ADCvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);

      canvas2DSigQA->SetLogz(1);
      PlotSimple2DZRange( canvas2DSigQA, hHighestADCAbovePedVsLayer, -10000, -10000, 0.1, 20000, textSizeRel, Form("%s/MaxADCAboveNoise_vsLayer.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "colz", true);    
      
      for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
        for (int h = 0; h< 2; h++){      
            PlotSimple2D( canvas2DSigQA, h2DToAvsnSample[ro][h],(double)it->second.samples, -10000, textSizeRel,
                              Form("%s/ToaVsNSample_Asic_%d_Half_%d.%s", outputDirPlots.Data(), ro, h, plotSuffix.Data()), 
                              it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d",ro,h));
            h2DWaveFormHalfAsicAll[ro][h]->GetXaxis()->SetRangeUser(-25, (it->second.samples)*25);
            Plot2DWithProfile( canvas2DSigQA, h2DWaveFormHalfAsicAll[ro][h], hWaveFormHalfAsicAll[ro][h], -10000, -10000, textSizeRel,
                              Form("%s/Waveform_Asic_%d_Half_%d.%s", outputDirPlots.Data(), ro, h, plotSuffix.Data()), 
                              it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d",ro,h), -1);
        }
      }

      TCanvas* canvas1DSimple = new TCanvas("canvas1DSimple","",0,0,1450,1300);  // gives the page size
      DefaultCanvasSettings( canvas1DSimple, 0.08, 0.03, 0.03, 0.07);

      PlotSimple1D(canvas1DSimple, hSampleTOA, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleToA.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);      
    }

    Double_t maxHG = 600;
    Double_t maxLG = 200;
    // print general calib info
    calib.PrintGlobalInfo();  
    
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Multi panel plotting
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++      
    std::cout <<"DETECTOR CONF: "<< detConf << std::endl;
    MultiCanvas panelPlot(detConf, "Transfer");
    bool init1D = panelPlot.Initialize(1);
    MultiCanvas panelPlot2D(detConf, "Transfer2D");
    bool init2D = panelPlot2D.Initialize(2);
    
    if (typeRO == ReadOut::Type::Caen) {
      panelPlot2D.PlotCorr2DLayer(hSpectra, 0, -20, 340, 0, 4000,
                                  Form("%s/LGHG2D_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
      if (EventCleanup) 
        panelPlot2D.PlotCorr2DLayer(hSpectraTrigg, 0, -20, 340, 0, 4000,
                                    Form("%s/LGHG2DRejected_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
      
    } else {
      panelPlot2D.PlotCorr2DLayer(hSpectra, 1, 0, it->second.samples+1, 0, 1000,
                                  Form("%s/Waveform",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
      panelPlot2D.PlotCorr2DLayer(hSpectraTrigg, 1, 0, it->second.samples+1, 0, 1000,
                                  Form("%s/WaveformSignal",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );  
    }
        
    if (ExtPlot > 1){
      panelPlot.PlotNoiseWithFits(hSpectra, 0, -100, maxHG, 1.2, 
                                Form("%s/SpectraWithNoiseFit_HG",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      if (typeRO == ReadOut::Type::Caen){
        panelPlot.PlotNoiseWithFits(hSpectra, 1, -20, maxLG, 1.2, 
                                Form("%s/SpectraWithNoiseFit_LG",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);        
      }
    }
  }
  
  return true;
} // end Analyses::TransferCalib()


// ****************************************************************************
// Reevaluate LGHG Corr for CAEN data
// ****************************************************************************
bool Analyses::ReevaluateLGHGCorr(void){
  std::cout<<"Reevaluate LG-HG corr for CAEN data"<<std::endl;
  int evts=TdataIn->GetEntries();

  // initialize lookup-table run list
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  std::map<int,TileSpectra> hSpectra;
  std::map<int, TileSpectra>::iterator ithSpectra;
  // Find detector config
  DetConf::Type detConf = setup->GetDetectorConfig();
  
  // initialize calib
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  std::map<int,short> bcmap;
  std::map<int,short>::iterator bcmapIte;
  if (CalcBadChannel == 1)
    bcmap = ReadExternalBadChannelMap();
  
  // intialize run infos & reset calib object to correct run number
  TdataIn->GetEntry(0);     // use first event to get infos
  int runNr             = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumber(runNr);
  calib.SetBeginRunTime(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  std::map<int,RunInfo>::iterator it=ri.find(runNr);

  if (typeRO !=  ReadOut::Type::Caen){
    std::cout << "This function is not applicable for the given readout type, aborting ReevaluateLGHGCorr" << std::endl;
  }
  
  std::cout << "*****************************************************************" << std::endl;
  std::cout << "******************** Original calib *****************************" << std::endl;
  std::cout << "*****************************************************************" << std::endl;
  calib.PrintDetailedGlobalInfo();
  std::cout << "*****************************************************************" << std::endl;
  double avHGLGCorrOrg   = calib.GetAverageHGLGCorr();
  double avHGLGOffCorrOrg= calib.GetAverageHGLGCorrOff();
  double avLGHGCorrOrg   = calib.GetAverageLGHGCorr();
  double avLGHGOffCorrOrg= calib.GetAverageLGHGCorrOff();
    
  //==================================================================================
  // create additional output hist 
  //==================================================================================
  if (!CreateOutputRootHistFile()) return false;

  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->cd("IndividualCells");
  
  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");  
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  
  if (EventCleanup == 1){
    std::cout << "==============================================================================" << std::endl;
    std::cout << "==============================================================================" << std::endl;
    if (calib.GetAverageScaleHigh() != -10000 ){
      std::cout << "resetting rejection thresholds with average HG Scale" << std::endl;
      cleanupLGTh   =  ((calib.GetAverageScaleHigh()-calib.GetAverageLGHGCorrOff())/calib.GetAverageLGHGCorr() )* 2.5;
      cleanupHGTh   =  calib.GetAverageScaleHigh()*1.5;
    }
    std::cout << "Thresholds for rejections: \t LG: " << cleanupLGTh << "\t HG: " << cleanupHGTh << std::endl;
    std::cout << "==============================================================================" << std::endl;
    std::cout << "==============================================================================" << std::endl;
  }
  int rejectedEvents  = 0;

  
  //==================================================================================
  // process events from tree:
  // - fill spectra plots for cross checking
  //==================================================================================
  for(int i=0; i<evts && i < maxEvents ; i++){
    if (i%5000 == 0&& i > 0 && debug > 0) std::cout << "Reading " <<  i << "/" << evts << " events"<< std::endl;
    if (debug > 2 && typeRO == ReadOut::Type::Hgcroc){
      std::cout << "************************************* NEW EVENT " << i << "  *********************************" << std::endl;
    }
    TdataIn->GetEntry(i);
   
    bool bREvent = false;
    if (EventCleanup == 1){
      if (!event.CheckEventIntegrity(calib, cleanupLGTh, cleanupHGTh)){
        rejectedEvents++;
        bREvent = true;
        continue;
      }
    }

    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    for(int j=0; j<event.GetNTiles(); j++){
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // histo filling for CAEN specific things
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      Caen* aTile=(Caen*)event.GetTile(j);
      ithSpectra=hSpectra.find(aTile->GetCellID());
      double hgCorr = aTile->GetADCHigh()-calib.GetPedestalMeanH(aTile->GetCellID());
      double lgCorr = aTile->GetADCLow()-calib.GetPedestalMeanL(aTile->GetCellID());
      // fill spectra histos
      if(ithSpectra!=hSpectra.end()){
        ithSpectra->second.FillExtCAEN(lgCorr,hgCorr, 0., 0.);
      } else {
        RootOutputHist->cd("IndividualCells");
        hSpectra[aTile->GetCellID()]=TileSpectra("All",2,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
        hSpectra[aTile->GetCellID()].FillExtCAEN(lgCorr,hgCorr, 0., 0.);
        RootOutput->cd();
      }
    }
    RootOutput->cd();
    // fill tree
    if (!bREvent) TdataOut->Fill();
  }
  // write tree
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();

  if (EventCleanup == 1){
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << rejectedEvents<< "\t/" << maxEvents  << " rejected CAEN events due to corrupted data for single channels!"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
  }
  
  //==================================================================================
  // Setup general plotting infos
  //==================================================================================  
  TString outputDirPlots = GetPlotOutputDir();
  Double_t textSizeRel = 0.035;

  if (CalcBadChannel > 0 || ExtPlot > 0) {
    gSystem->Exec("mkdir -p "+outputDirPlots);
    StyleSettingsBasics("pdf");
    SetPlotStyle();  
  }
  int maxChannelPerLayer             = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod    = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);
  
  //==================================================================================
  // Application of external bad channel map
  //==================================================================================
  if (CalcBadChannel == 1 ){
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Create monitoring histos for BC extraction
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  

    // monitoring applied pedestals
    TH1D* hBCvsCellID      = new TH1D( "hBC_vsCellID","Bad Channel vs CellID ; cell ID; BC flag ",
                                              setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hBCvsCellID->SetDirectory(0);
    TH2D* hBCVsLayer   = new TH2D( "hBCVsLayer","Bad Channel Map; layer; brd channel; BC flag  ",
                                              setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
    hBCVsLayer->SetDirectory(0);

    int currCells = 0;
    if ( debug > 0 && CalcBadChannel == 1)
      std::cout << "============================== setting bad channel according to external map" << std::endl;
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // evaluate each tile spectrum & set BC flag
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
      if (currCells%20 == 0 && currCells > 0 && debug > 0)
        std::cout << "============================== cell " <<  currCells << " / " << hSpectra.size() << " cells" << std::endl;
      currCells++;
      short bc   = 3;
      if ( bcmap.size() > 0 ) {
        bcmapIte  = bcmap.find(ithSpectra->second.GetCellID());
        if(bcmapIte!=bcmap.end())
          bc        = bcmapIte->second;
        else 
          bc        = 3;
      } 
      
      long cellID   = ithSpectra->second.GetCellID();
      ithSpectra->second.SetBadChannelInCalib(bc);
      
      // initializing pedestal fits from calib file
      ithSpectra->second.InitializeNoiseFitsFromCalib();
      
      // histo filling
      int layer     = setup->GetLayer(cellID);
      int chInLayer = setup->GetChannelInLayerFull(cellID,detConf);
      if (debug > 0 && bc > -1 && bc < 3)
        std::cout << "\t" << cellID << "\t" << layer << "\t" << setup->GetRow(cellID) << "\t" << setup->GetColumn(cellID)<< "\t" << setup->GetModule(cellID) << " - quality flag: " << bc << "\t" << calib.GetBadChannel(cellID) << "\t ped H: " << calib.GetPedestalMeanH(cellID) << "\t ped L: " << calib.GetPedestalMeanL(cellID)<< std::endl;

      hBCvsCellID->SetBinContent(hBCvsCellID->FindBin(cellID), calib.GetBadChannel(cellID));
      int bin2D     = hBCVsLayer->FindBin(layer,chInLayer);
      hBCVsLayer->SetBinContent(bin2D, calib.GetBadChannel(cellID));
    }
    
    hBCvsCellID->Write();
    hBCVsLayer->Write();

    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Create canvases for channel overview plotting
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Get run info object
    // create directory for plot output
  
    TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
    DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);

    canvas2DCorr->SetLogz(0);
    
    PlotSimple2DZRange( canvas2DCorr, hBCVsLayer, -10000, -10000, -0.1, 3.1, textSizeRel, Form("%s/BadChannelMap.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "colz", true);    
    calib.SetBCCalib(true);
  }

  //==================================================================================
  // Reevaluation of LG-HG and HG-LG factors
  //==================================================================================
  TH2D* hLGHGCorrVsLayer = new TH2D( "hLGHGCorrVsLayer","LG-HG corr; layer; brd channel; a_{LG-HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hLGHGCorrVsLayer->SetDirectory(0);
  TH2D* hLGHGCorrRatioVsLayer = new TH2D( "hLGHGCorrRatioVsLayer","LG-HG corr old/new; layer; brd channel; a_{LG-HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hLGHGCorrRatioVsLayer->SetDirectory(0);
  TH2D* hLGHGCorrOffsetVsLayer = new TH2D( "hLGHGCorrOffsetVsLayer","LG-HG corr offset; layer; brd channel; b_{LG-HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hLGHGCorrOffsetVsLayer->SetDirectory(0);
  TH2D* hLGHGCorrOffsetRatioVsLayer = new TH2D( "hLGHGCorrOffsetRatioVsLayer","LG-HG corr offset old/new; layer; brd channel; b_{LG-HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hLGHGCorrOffsetRatioVsLayer->SetDirectory(0);
  
  int currCells = 0;
  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
    if (currCells%20 == 0 && currCells > 0 && debug > 0)
      std::cout << "============================== cell " <<  currCells << " / " << hSpectra.size() << " cells" << std::endl;
    currCells++;
    long cellID   = ithSpectra->second.GetCellID();
    
    // histo filling
    int layer     = setup->GetLayer(cellID);
    int chInLayer = setup->GetChannelInLayerFull(cellID,detConf);
    int bin2D     = hLGHGCorrVsLayer->FindBin(layer,chInLayer);

    double lghgcorrB    = calib.GetLGHGCorr(cellID);
    double lghgcorrOffB = calib.GetLGHGCorrOff(cellID);
    
    // fitting LG-HG, HG-LG
    bool isGood=ithSpectra->second.FitLGHGCorr(debug,true);
    double lghgcorrA    = calib.GetLGHGCorr(cellID);
    double lghgcorrOffA = calib.GetLGHGCorrOff(cellID);
    
    // fill histos
    if (ithSpectra->second.GetCorrModel(0)){
      double ratiolghgcorr    = lghgcorrB/lghgcorrA;
      double ratiolghgcorrOff = lghgcorrOffB/lghgcorrOffA;
      hLGHGCorrVsLayer->SetBinContent(bin2D,ithSpectra->second.GetCorrModel(0)->GetParameter(1));
      hLGHGCorrVsLayer->SetBinError(bin2D,ithSpectra->second.GetCorrModel(0)->GetParError(1));
      hLGHGCorrOffsetVsLayer->SetBinContent(bin2D,ithSpectra->second.GetCorrModel(0)->GetParameter(0));
      hLGHGCorrOffsetVsLayer->SetBinError(bin2D,ithSpectra->second.GetCorrModel(0)->GetParError(0));
      hLGHGCorrRatioVsLayer->SetBinContent(bin2D,ratiolghgcorr);
      hLGHGCorrOffsetRatioVsLayer->SetBinContent(bin2D,ratiolghgcorrOff);      
    }
  }
  
  std::cout << "*****************************************************************" << std::endl;
  std::cout << "******************** Modified calib *****************************" << std::endl;
  std::cout << "*****************************************************************" << std::endl;
  calib.PrintDetailedGlobalInfo();
  std::cout << "*****************************************************************" << std::endl;
  
  
  //==================================================================================
  // write calib output to root-tree output file
  //==================================================================================  
  RootOutput->cd();
  // print calib file to text file
  std::cout<<"What is the value? <ped mean high>: "<<calib.GetAveragePedestalMeanHigh() << "\t good channels: " << calib.GetNumberOfChannelsWithBCflag(3) <<std::endl;
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }
  // write calib output to 
  TcalibOut->Fill();
  TcalibOut->Write();
  // close file
  RootOutput->Close();

  //==================================================================================
  // write histo output to file as cross check
  //==================================================================================    
  RootOutputHist->cd();
    hLGHGCorrVsLayer->Write();
    hLGHGCorrOffsetVsLayer->Write();
    hLGHGCorrRatioVsLayer->Write();
    hLGHGCorrOffsetRatioVsLayer->Write();
  // save individual cell spectra
  RootOutputHist->cd("IndividualCells");
  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
    ithSpectra->second.WriteExt(true);
  }
  // close root histo output file
  RootOutputHist->Close();
  // close root input file
  RootInput->Close();
  
  //==================================================================================
  // Create plots in case extended plotting is enabled for waveforms
  //==================================================================================
  if (ExtPlot > 0){
    double avHGLGCorr   = calib.GetAverageHGLGCorr();
    double avHGLGOffCorr= calib.GetAverageHGLGCorrOff();
    double avLGHGCorr   = calib.GetAverageLGHGCorr();
    double avLGHGOffCorr= calib.GetAverageLGHGCorrOff();

    TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
    DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);  
    canvas2DCorr->SetLogz(0);
  
    PlotSimple2D( canvas2DCorr, hLGHGCorrVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_HG_Corr.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT a_{LGHG} #GT = %.1f", avLGHGCorr));
    PlotSimple2D( canvas2DCorr, hLGHGCorrOffsetVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_HG_CorrOffset.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kTRUE, "colz", true, Form( "#LT b_{LGHG} #GT = %.1f", avLGHGOffCorr));
    PlotSimple2D( canvas2DCorr, hLGHGCorrRatioVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_HG_Corr_Ratio.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT a_{LGHG} #GT = %.1f", avLGHGCorrOrg/avLGHGCorr));
    PlotSimple2D( canvas2DCorr, hLGHGCorrOffsetRatioVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_HG_CorrOffset_Ratio.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT b_{LGHG} #GT = %.1f", avLGHGOffCorrOrg/avLGHGOffCorr));
    
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Multi panel plotting
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++      
    MultiCanvas panelPlot2D(detConf, "Transfer2D");
    bool init2D = panelPlot2D.Initialize(2);
    
    panelPlot2D.PlotCorr2DLayer(hSpectra, 0, -20, 340, 0, 4000,
                                  Form("%s/LGHG2D_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  }
  
  return true;
} // end Analyses::ReevaluateLGHGCorr()


// ****************************************************************************
// Analyse waveform
// ****************************************************************************
bool Analyses::VisualizeWaveform(void){
  std::cout<<"Visualize Waveform"<<std::endl;
  int evts=TdataIn->GetEntries();

  // Find detector config
  DetConf::Type detConf = setup->GetDetectorConfig();

  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  std::map<int,TileSpectra> hSpectra;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int,TileSpectra> hSpectraTrigg;
  std::map<int, TileSpectra>::iterator ithSpectraTrigg;
  TcalibIn->GetEntry(0);
  
  // reading first event in tree to extract runnumber & RO-type
  TdataIn->GetEntry(0);
  Int_t runNr           = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumber(runNr);
  calib.SetBeginRunTime(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;

  if (typeRO != ReadOut::Type::Hgcroc){
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "This routine is not meant to run on CAEN data! Please check you are loading the correct inputs! \n ABORTING!!!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    return false; 
  }
  
  //==================================================================================
  // create additional output hist
  //==================================================================================
  if (!CreateOutputRootHistFile()) return false;
  
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->mkdir("IndividualCellsTrigg");
  RootOutputHist->cd("IndividualCells");
  
  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");  
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  
  //==================================================================================
  // setup waveform builder for HGCROC data
  //==================================================================================
  waveform_fit_base *waveform_builder = nullptr;
  if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101 ){
    waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
  } else {
    waveform_builder = new max_sample_fit();
  }
  
  //==================================================================================
  // process events from tree
  //==================================================================================
  for(int i=0; i<evts && i < maxEvents ; i++){
    if (i%5000 == 0&& i > 0 && debug > 0) std::cout << "Reading " <<  i << "/" << evts << " events"<< std::endl;
    if (debug > 2 ){
      std::cout << "************************************* NEW EVENT " << i << "  *********************************" << std::endl;
    }
    TdataIn->GetEntry(i);   
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++    
    for(int j=0; j<event.GetNTiles(); j++){
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      // histo filling for HGCROC specific things 
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++        
      Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
      int cellID = aTile->GetCellID();
      ithSpectra=hSpectra.find(cellID);
      ithSpectraTrigg=hSpectraTrigg.find(cellID);
      
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      // possibly reevaluate waveform
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      if (GetHGCROCOptInteg() > 99){
        // pedestals
        double ped    = calib.GetPedestalMeanL(cellID);
        double pedErr = calib.GetPedestalSigL(cellID);
        if (ped == -1000){
          ped     = calib.GetPedestalMeanH(cellID);
          pedErr  = calib.GetPedestalSigH(cellID);
          if (ped == -1000){
            ped     = aTile->GetPedestal();
            pedErr  = 5;
          }
        }
        // reevaluate waveform
        waveform_builder->set_waveform(aTile->GetADCWaveform());
        waveform_builder->fit_with_average_ped(ped);
        aTile->SetIntegratedADC(waveform_builder->get_E());
        aTile->SetPedestal(waveform_builder->get_pedestal());
      }
      
      // obtain integrated tile quantities for histo filling
      double adc = aTile->GetIntegratedADC();
      double tot = aTile->GetRawTOT();
      double toa = aTile->GetRawTOA();
      // obtain samples in which TOA, TOT, maximum ADC are firing
      Int_t nSampTOA    = aTile->GetCorrectedFirstTOASample(calib.GetToAOff(cellID));        
      Int_t nOffEmpty   = 2;
      
      // fill spectra histos
      if(ithSpectra!=hSpectra.end()){
        ithSpectra->second.FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
        ithSpectra->second.FillWaveformVsTime(aTile->GetADCWaveform(), aTile->GetCorrectedTOA(), aTile->GetPedestal(),nOffEmpty);
      } else {
        RootOutputHist->cd("IndividualCells");
        hSpectra[cellID]=TileSpectra("full",3,cellID,calib.GetTileCalib(cellID),event.GetROtype(), nSampleHGCROCInt, debug);
        hSpectra[cellID].FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
        hSpectra[cellID].FillWaveformVsTime(aTile->GetADCWaveform(), aTile->GetCorrectedTOA(), aTile->GetPedestal(),nOffEmpty);
      }
      // fill spectra histos for signals with ToA
      if (toa > 0 ){      // needed for summing tests
        if(ithSpectraTrigg!=hSpectraTrigg.end()){
          ithSpectraTrigg->second.FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
          ithSpectraTrigg->second.FillWaveformVsTime(aTile->GetADCWaveform(), aTile->GetCorrectedTOA(), aTile->GetPedestal(),nOffEmpty);
        } else {
          RootOutputHist->cd("IndividualCellsTrigg");
          hSpectraTrigg[cellID]=TileSpectra("signal",3,cellID,calib.GetTileCalib(cellID),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectraTrigg[cellID].FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
          hSpectraTrigg[cellID].FillWaveformVsTime(aTile->GetADCWaveform(), aTile->GetCorrectedTOA(), aTile->GetPedestal(),nOffEmpty);
        }
      }
    }
  }

  //==================================================================================
  // Setup general plotting infos
  //==================================================================================    
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  TString outputDirPlots = GetPlotOutputDir();
  Double_t textSizeRel = 0.035;

  gSystem->Exec("mkdir -p "+outputDirPlots);
  StyleSettingsBasics("pdf");
  SetPlotStyle();  
  
  // print general calib info
  calib.PrintGlobalInfo();  

  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // plot single layers 
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  MultiCanvas panelPlot(detConf, "VisuWave");
  bool init1D = panelPlot.Initialize(1);
  MultiCanvas panelPlot2D(detConf, "VisuWave2D");
  bool init2D = panelPlot2D.Initialize(2);
    
  panelPlot2D.PlotCorr2DLayer(hSpectra, 1, -25000, (it->second.samples)*25000, 0, 300,
                              Form("%s/Waveform",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer  );
  panelPlot2D.PlotCorr2DLayer(hSpectra, 2, 0, 1024, 0, 300,
                              Form("%s/TOA_ADC",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  panelPlot2D.PlotCorr2DLayer(hSpectra, 3, 0, 1024, 0, it->second.samples,
                              Form("%s/TOA_Sample",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  panelPlot2D.PlotCorr2DLayer(hSpectraTrigg, 1, -25000, (it->second.samples)*25000, 0, 300,
                              Form("%s/WaveformSignal",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  panelPlot2D.PlotCorr2DLayer(hSpectraTrigg, 2, 0, 1024, 0, 300,
                              Form("%s/TOA_ADC_Signal",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  panelPlot2D.PlotCorr2DLayer(hSpectraTrigg, 3, 0, 1024, 0, it->second.samples,
                              Form("%s/TOA_Sample_Signal",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer );
  if (ExtPlot > 1){
    panelPlot.PlotSpectra( hSpectra, 0, -100, 1024, 1.2, 
                           Form("%s/Spectra_ADC" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
    panelPlot.PlotSpectra( hSpectra, 3, 0, 1024, 1.2, 
                           Form("%s/TOA" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
    panelPlot.PlotSpectra( hSpectra, 4, 0, 4096, 1.2, 
                           Form("%s/TOT" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
  }
  
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // store individual histogram outputs
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  RootOutputHist->cd();
  RootOutputHist->cd("IndividualCells");
  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
    ithSpectra->second.WriteExt(true);
  }
  RootOutputHist->cd("IndividualCellsTrigg");
  if (typeRO == ReadOut::Type::Hgcroc){
    for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){
      ithSpectraTrigg->second.WriteExt(true);
    }
  }
  RootInput->Close();
  return true;
} // end Analyses::VisualizeWaveform()

//***********************************************************************************************
//*********************** intial scaling calculation function *********************************
//***********************************************************************************************
bool Analyses::GetScaling(void){ 
  std::cout<<"GetScaling"<<std::endl;
  auto start = std::chrono::steady_clock::now();
  
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  std::map<int,TileSpectra> hSpectra;
  std::map<int,TileSpectra> hSpectraTrigg;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int, TileSpectra>::iterator ithSpectraTrigg;

  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");  
  if (!CreateOutputRootHistFile()) return false;

  // reading calib from file
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  // reading first event in tree to extract runnumber & RO-type
  TdataIn->GetEntry(0);
  int evts=TdataIn->GetEntries();
  Int_t runNr           = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  std::cout<< "Total number of events: " << evts << std::endl;
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  // reseting run numbers for Mip calib
  calib.SetRunNumberMip(runNr);
  calib.SetBeginRunTimeMip(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;  // Get run info object
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  // set year of data taking in case adjustments are necessary
  SetYear(it->second.year);
  
  
  
  // find detector config
  DetConf::Type detConf   = setup->GetDetectorConfig();
  
  //==================================================================================
  // setup waveform builder for HGCROC data
  //==================================================================================
  waveform_fit_base *waveform_builder = nullptr;
  if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101){
    waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
  } else {
    waveform_builder = new max_sample_fit();
  }
  
  //==================================================================================
  // first pass over tree to extract spectra 
  //==================================================================================
  // entering histoOutput file
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->cd("IndividualCells");

  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  // set debug frequency
  int evtDeb = 5000;
  if (typeRO != ReadOut::Type::Caen)
    evtDeb = 2500;
  
  for(int i=0; i<evts && i < maxEvents; i++){ // GetScaling() first pass through tree
    TdataIn->GetEntry(i);
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // reset calib object info 
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    if (i%evtDeb == 0 && i > 0 && debug > 0){
      auto end = std::chrono::steady_clock::now();
      auto duration = std::chrono::duration_cast<std::chrono::seconds>(end - start);
      std::cout << "Step 0: Reading " <<  i << " / " << evts << " events"  << " duration: " << duration.count() << " seconds"<< std::endl;
    }
    if (i == 0 && debug > 2) std::cout << "decoding cell IDs" << std::endl ;
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    for(int j=0; j<event.GetNTiles(); j++){ // loop over tiles in event
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // CAEN treatment
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++      
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        
        ithSpectra=hSpectra.find(aTile->GetCellID());
        double hgCorr = aTile->GetADCHigh()-calib.GetPedestalMeanH(aTile->GetCellID());
        double lgCorr = aTile->GetADCLow()-calib.GetPedestalMeanL(aTile->GetCellID());
        
        // fill spectra histos    
        if(ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillSpectraCAEN(lgCorr,hgCorr);
          if (hgCorr > 3*calib.GetPedestalSigH(aTile->GetCellID()) && lgCorr > 3*calib.GetPedestalSigL(aTile->GetCellID()) && hgCorr < 3900 )
            ithSpectra->second.FillCorrCAEN(lgCorr,hgCorr);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[aTile->GetCellID()]=TileSpectra("mip1st",aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[aTile->GetCellID()].FillSpectraCAEN(lgCorr,hgCorr);;
          if (hgCorr > 3*calib.GetPedestalSigH(aTile->GetCellID()) && lgCorr > 3*calib.GetPedestalSigL(aTile->GetCellID() && hgCorr < 3900) )
            hSpectra[aTile->GetCellID()].FillCorrCAEN(lgCorr,hgCorr);
          RootOutput->cd();
        }
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // HGCROC treatment
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      } else if (typeRO == ReadOut::Type::Hgcroc) { 
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        long cellID = aTile->GetCellID();
        
        //-------------------------------------------------------------------------------
        // possibly reevaluate waveform
        //-------------------------------------------------------------------------------
        if (GetHGCROCOptInteg() > 99){
          // pedestals
          double ped    = calib.GetPedestalMeanL(cellID);
          double pedErr = calib.GetPedestalSigL(cellID);
          if (ped == -1000){
            ped     = calib.GetPedestalMeanH(cellID);
            pedErr  = calib.GetPedestalSigH(cellID);
            if (ped == -1000){
              ped     = aTile->GetPedestal();
              pedErr  = 5;
            }
          }
          // reevaluate waveform
          waveform_builder->set_waveform(aTile->GetADCWaveform());
          waveform_builder->fit_with_average_ped(ped);
          aTile->SetIntegratedADC(waveform_builder->get_E());
          aTile->SetPedestal(waveform_builder->get_pedestal());
        }
        
        ithSpectra=hSpectra.find(cellID);
        double adc = aTile->GetIntegratedADC();        
        double tot = aTile->GetRawTOT();
        double toa = aTile->GetRawTOA();

        // for CalibSummary:
        // get voltage for the run (Setup?) event.GetVop()
        // run number is runNr
        
        // fill spectra histos    
        if(ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillHGCROC(adc,toa,tot);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[cellID]=TileSpectra("mip1st",cellID,calib.GetTileCalib(cellID),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[cellID].FillHGCROC(adc,toa,tot);
          RootOutput->cd();
        }
        
      } // end HGCROC treatment
    } // end loop over tiles in event 
    RootOutput->cd();
  } // GetScaling() end first pass through tree (loop over events)
  // TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  RootOutputHist->cd();
 
  //==================================================================================
  // Monitoring histos for calib parameters & fits results of 1st iteration 
  //==================================================================================
  int maxChannelPerLayer             = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod    = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);

  // monitoring applied pedestals
  TH1D* hMeanPedHGvsCellID      = new TH1D( "hMeanPedHG_vsCellID","mean Ped High Gain vs CellID ; cell ID; #mu_{noise, HG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMeanPedHGvsCellID->SetDirectory(0);
  TH1D* hMeanPedHG              = new TH1D( "hMeanPedHG","mean Ped High Gain ; #mu_{noise, HG} (arb. units); counts ",
                                            500, -0.5, 500-0.5);
  hMeanPedHG->SetDirectory(0);
  TH2D* hspectraHGMeanVsLayer   = new TH2D( "hspectraHGMeanVsLayer","Mean Ped High Gain; layer; brd channel; #mu_{Ped HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGMeanVsLayer->SetDirectory(0);
  TH2D* hspectraHGSigmaVsLayer  = new TH2D( "hspectraHGSigmaVsLayer","Sigma Ped High Gain; layer; brd channel; #sigma_{Ped HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGSigmaVsLayer->SetDirectory(0);
  TH1D* hMeanPedLGvsCellID      = new TH1D( "hMeanPedLG_vsCellID","mean Ped Low Gain vs CellID ; cell ID; #mu_{noise, LG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMeanPedLGvsCellID->SetDirectory(0);
  TH1D* hMeanPedLG             = new TH1D( "hMeanPedLG","mean Ped Low Gain ; #mu_{noise, LG} (arb. units); counts ",
                                            500, -0.5, 500-0.5);
  hMeanPedLG->SetDirectory(0);
  TH2D* hspectraLGMeanVsLayer   = new TH2D( "hspectraLGMeanVsLayer","Mean Ped Low Gain; layer; brd channel; #mu_{PED LG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGMeanVsLayer->SetDirectory(0);
  TH2D* hspectraLGSigmaVsLayer  = new TH2D( "hspectraLGSigmaVsLayer","Sigma Ped Low Gain; layer; brd channel; #sigma_{Ped LG} (arb. units)",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGSigmaVsLayer->SetDirectory(0);
  // monitoring 1st iteration mip fits
  TH2D* hspectraHGMaxVsLayer1st   = new TH2D( "hspectraHGMaxVsLayer_1st","Max High Gain; layer; brd channel; Max_{HG, 1^{st}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGMaxVsLayer1st->SetDirectory(0);
  TH2D* hspectraHGFWHMVsLayer1st   = new TH2D( "hspectraHGFWHMVsLayer_1st","FWHM High Gain; layer; brd channel; FWHM_{HG, 1^{st}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGFWHMVsLayer1st->SetDirectory(0);
  TH2D* hspectraHGLMPVVsLayer1st   = new TH2D( "hspectraHGLMPVVsLayer_1st","MPV High Gain; layer; brd channel; MPV_{HG, 1^{st}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGLMPVVsLayer1st->SetDirectory(0);
  TH2D* hspectraHGLSigmaVsLayer1st = new TH2D( "hspectraHGLSigmaVsLayer_1st","Sigma Landau High Gain; layer; brd channel; #sigma_{L,HG, 1^{st}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGLSigmaVsLayer1st->SetDirectory(0);
  TH2D* hspectraHGGSigmaVsLayer1st = new TH2D( "hspectraHGGSigmaVsLayer_1st","Sigma Gauss High Gain; layer; brd channel; #sigma_{G,HG, 1^{st}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGGSigmaVsLayer1st->SetDirectory(0);
  TH2D* hLGHGCorrVsLayer = new TH2D( "hLGHGCorrVsLayer","LG-HG corr; layer; brd channel; a_{LG-HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hLGHGCorrVsLayer->SetDirectory(0);
  TH2D* hHGLGCorrVsLayer = new TH2D( "hHGLGCorrVsLayer","HG-LG corr; layer; brd channel; a_{HG-LG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hHGLGCorrVsLayer->SetDirectory(0);
  TH2D* hLGHGCorrOffsetVsLayer = new TH2D( "hLGHGCorrOffsetVsLayer","LG-HG corr offset; layer; brd channel; b_{LG-HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hLGHGCorrOffsetVsLayer->SetDirectory(0);
  TH2D* hHGLGCorrOffsetVsLayer = new TH2D( "hHGLGCorrVsLayer","HG-LG corr offset; layer; brd channel; b_{HG-LG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hHGLGCorrOffsetVsLayer->SetDirectory(0);
  
  TH1D* hMaxHG1st             = new TH1D( "hMaxHG1st","Max High Gain ;Max_{HG, 1^{st}} (arb. units) ; counts ",
                                            2000, -0.5, 2000-0.5);
  hMaxHG1st->SetDirectory(0);
  TH1D* hLGHGCorr             = new TH1D( "hLGHGCorr","LG-HG corr ; a_{LG-HG} (arb. units) ; counts ",
                                            400, -20, 20);
  hLGHGCorr->SetDirectory(0);
  TH1D* hHGLGCorr             = new TH1D( "hHGLGCorr","LG-HG corr ; a_{HG-LG} (arb. units) ; counts ",
                                            400, -1., 1.);
  hHGLGCorr->SetDirectory(0);

  TH1D* hNPosTrigg            = new TH1D( "hNPosTrigg","Positions triggered ;# Pos_{trig} (arb. units) ; counts ", 
                                          maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hNPosTrigg->SetDirectory(0);
  
  
  // fit pedestal
  double* parameters    = new double[6];
  double* parErrAndRes  = new double[6];
  bool isGood;
  int currCells = 0;
  if ( debug > 0)
    std::cout << "============================== starting fitting 1st iteration" << std::endl;
  //==================================================================================
  // 1st iteration of fitting of individual cell spectra
  //==================================================================================
  for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){ // 1st iteration, loop through spectra
    if (currCells%20 == 0 && currCells > 0 && debug > 0)
      std::cout << "============================== cell " <<  currCells << " / " << hSpectra.size() << " cells" << std::endl;
    currCells++;
    // reset parameters & errors
    for (int p = 0; p < 6; p++){
      parameters[p]   = 0;
      parErrAndRes[p] = 0;
    }
    // fit MIP for CAEN HG/ HGCROC ADC
    isGood        = ithSpectra->second.FitMipHG(parameters, parErrAndRes, debug, yearData, false, calib.GetVov(), 1);
	
    // fill cross-check histos
    long cellID   = ithSpectra->second.GetCellID();
    int layer     = setup->GetLayer(cellID);
    int chInLayer = setup->GetChannelInLayerFull(cellID, detConf);
    hMeanPedHGvsCellID->SetBinContent(hMeanPedHGvsCellID->FindBin(cellID), calib.GetPedestalMeanH(cellID));
    hMeanPedLGvsCellID->SetBinContent(hMeanPedLGvsCellID->FindBin(cellID), calib.GetPedestalMeanL(cellID));
    hMeanPedHG->Fill(calib.GetPedestalMeanH(cellID));
    hMeanPedLG->Fill(calib.GetPedestalMeanL(cellID));
    
    int bin2D     = hspectraHGMeanVsLayer->FindBin(layer,chInLayer);
    hspectraHGMeanVsLayer->SetBinContent(bin2D, calib.GetPedestalMeanH(cellID));
    hspectraHGSigmaVsLayer->SetBinContent(bin2D, calib.GetPedestalSigH(cellID));
    hspectraLGMeanVsLayer->SetBinContent(bin2D, calib.GetPedestalMeanL(cellID));
    hspectraLGSigmaVsLayer->SetBinContent(bin2D, calib.GetPedestalSigL(cellID));

    if (isGood){
      // get uncertainty on HG Max
      double rel_err_L_MPV = parErrAndRes[1]/parameters[1]; // Landau MPV error / MPV
      double sigma_Max = rel_err_L_MPV * parameters[4]; // relative MPV err * Max ADC value
      hspectraHGMaxVsLayer1st->SetBinContent(bin2D, parameters[4]);
      hspectraHGMaxVsLayer1st->SetBinError(bin2D, sigma_Max);
      hspectraHGFWHMVsLayer1st->SetBinContent(bin2D, parameters[5]);
      hspectraHGLMPVVsLayer1st->SetBinContent(bin2D, parameters[1]);
      hspectraHGLMPVVsLayer1st->SetBinError(bin2D, parErrAndRes[1]);
      hspectraHGLSigmaVsLayer1st->SetBinContent(bin2D, parameters[0]);
      hspectraHGLSigmaVsLayer1st->SetBinError(bin2D, parErrAndRes[0]);
      hspectraHGGSigmaVsLayer1st->SetBinContent(bin2D, parameters[3]);
      hspectraHGGSigmaVsLayer1st->SetBinError(bin2D, parErrAndRes[3]);
      
      hMaxHG1st->Fill(parameters[4]);
    }
    
    // fit correlation LG-HG, HG-LG for CAEN data and fill histograms
    if (typeRO == ReadOut::Type::Caen) {
      // fitting LG-HG, HG-LG
      isGood=ithSpectra->second.FitCorrCAEN(debug);
      // fill histos
      if (ithSpectra->second.GetCorrModel(0)){
        hLGHGCorrVsLayer->SetBinContent(bin2D,ithSpectra->second.GetCorrModel(0)->GetParameter(1));
        hLGHGCorrVsLayer->SetBinError(bin2D,ithSpectra->second.GetCorrModel(0)->GetParError(1));
        hLGHGCorrOffsetVsLayer->SetBinContent(bin2D,ithSpectra->second.GetCorrModel(0)->GetParameter(0));
        hLGHGCorrOffsetVsLayer->SetBinError(bin2D,ithSpectra->second.GetCorrModel(0)->GetParError(0));
        hLGHGCorr->Fill(ithSpectra->second.GetCorrModel(0)->GetParameter(1));
      } 
      if (ithSpectra->second.GetCorrModel(1)){
        hHGLGCorrVsLayer->SetBinContent(bin2D,ithSpectra->second.GetCorrModel(1)->GetParameter(1));
        hHGLGCorrVsLayer->SetBinError(bin2D,ithSpectra->second.GetCorrModel(1)->GetParError(1));    
        hHGLGCorrOffsetVsLayer->SetBinContent(bin2D,ithSpectra->second.GetCorrModel(1)->GetParameter(0));
        hHGLGCorrOffsetVsLayer->SetBinError(bin2D,ithSpectra->second.GetCorrModel(1)->GetParError(0));    
        hHGLGCorr->Fill(ithSpectra->second.GetCorrModel(1)->GetParameter(1));
      }
    }
  } // end loop over spectra for 1st fitting iteration
  if ( debug > 0)
    std::cout << "============================== done fitting 1st iteration" << std::endl;

  //==================================================================================
  // setup additional monitoring histos
  //==================================================================================  
  TH1D* hHGTileSum[100]; // ATTENTION this array needs to be large enough to fit an entire plane 
  for (int c = 0; c < maxChannelPerLayer; c++ ){
    hHGTileSum[c] = new TH1D( Form("hHGTileSum_absChB%d",c),"av ADC surrounding cells ; ADC (arb. units); counts ",
                              4000, -0.5, 4000-0.5);
    hHGTileSum[c]->SetDirectory(0);
  }
  
  //==================================================================================
  // setup trigger sel & general selection parameters
  //==================================================================================
  TRandom3* rand    = new TRandom3();
  Int_t localTriggerTiles = 4;
  double factorMinTrigg   = 0.5;
  double factorMaxTrigg   = 4.;
  if (typeRO == ReadOut::Type::Caen){
    if (yearData == 2023){
      localTriggerTiles = 6;
      factorMaxTrigg    = 3.;
    }
  } else if (typeRO == ReadOut::Type::Hgcroc){
    localTriggerTiles = 6;
    factorMinTrigg    = 0.3;
  }
  
  RootOutputHist->mkdir("IndividualCellsTrigg");
  RootOutputHist->cd("IndividualCellsTrigg");  
  //==================================================================================
  // first fitting for each cell
  //==================================================================================
  int actCh1st = 0; 
  double averageScale = calib.GetAverageScaleHigh(actCh1st);
  int actChIalt                  = 0;
  double averageNTilesI          = 0.;
  double averageScalePerTile     = calib.GetAverageScaleHighPerSingleLayer(actChIalt, averageNTilesI);
  
  double meanPedSign  = calib.GetAveragePedestalSigHigh();
  double meanFWHMHG   = calib.GetAverageScaleWidthHigh();
  double avHGLGCorr   = calib.GetAverageHGLGCorr();
  double avHGLGOffCorr= calib.GetAverageHGLGCorrOff();
  double avLGHGCorr   = calib.GetAverageLGHGCorr();
  double avLGHGOffCorr= calib.GetAverageLGHGCorrOff();
  if (typeRO == ReadOut::Type::Caen){
    std::cout << "average HG mip: " << averageScale << "\t active ch: "<< actCh1st<< std::endl;
  } else {
    std::cout << "average mip: " << averageScale << " per tile mip: "<< averageScalePerTile << "\t act. ch: "<< actCh1st << "\t av tiles/seg "<< averageNTilesI << std::endl;
  }
  
  std::map<int,int> mapNActiveLayers;
  std::map<int,double> chargeTotChInLayer;
  
  for (int k = 0; k < maxChannelPerLayer;k++){
    mapNActiveLayers[k] = 0;
  }
  int eventsNoClearTrigg = 0;
  
  for(int i=0; i<evts && i < maxEvents; i++){ // loop over events
    TdataIn->GetEntry(i);
    if (i%evtDeb == 0 && i > 0 && debug > 0){
      auto end = std::chrono::steady_clock::now();
      auto duration = std::chrono::duration_cast<std::chrono::seconds>(end - start);
      std::cout << "1st step: Reading " <<  i << " / " << evts << " events"  << " duration: " << duration.count() << " seconds"<< std::endl;
    }

    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // find likely trigger region
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // CAEN column pre selection
    if (typeRO == ReadOut::Type::Caen) {
      for (int k = 0; k < maxChannelPerLayer;k++){
        chargeTotChInLayer[k] = 0;
      }
      for(int j=0; j<event.GetNTiles(); j++){
        Caen* aTile=(Caen*)event.GetTile(j);
        double hgCorr = aTile->GetADCHigh()-calib.GetPedestalMeanH(aTile->GetCellID());
        int chInLayer   = setup->GetChannelInLayerFull(aTile->GetCellID(), detConf);
        if (i == 0){
          if (calib.GetBCCalib()){
            if(calib.GetBadChannel(aTile->GetCellID())>1) 
              mapNActiveLayers[chInLayer]= mapNActiveLayers[chInLayer]+1;
          } else {
            mapNActiveLayers[chInLayer]= mapNActiveLayers[chInLayer]+1;
          }
        }
        if (calib.GetBCCalib() && calib.GetBadChannel(aTile->GetCellID())>1){
          chargeTotChInLayer[chInLayer] = chargeTotChInLayer[chInLayer]+hgCorr;
        } else if (!calib.GetBCCalib()){
          chargeTotChInLayer[chInLayer] = chargeTotChInLayer[chInLayer]+hgCorr;
        }
      }
      int nPosTrigg  = 0;
      for (int k = 0; k < maxChannelPerLayer;k++){
        chargeTotChInLayer[k] = chargeTotChInLayer[k]/(double)mapNActiveLayers[k];
        if (chargeTotChInLayer[k] > minFracTriggThre* meanPedSign)
          nPosTrigg++;
      }
      hNPosTrigg->Fill(nPosTrigg);
      if (nPosTrigg == 0){
        continue;
        eventsNoClearTrigg++;
      }  
    // HGCROC column pre selection
    } else if (typeRO == ReadOut::Type::Hgcroc) {
      for (int k = 0; k < maxChannelPerLayer;k++){
        chargeTotChInLayer[k] = 0;
      }
      for(int j=0; j<event.GetNTiles(); j++){
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        double adc      = aTile->GetIntegratedADC();
        int chInLayer   = setup->GetChannelInLayerFull(aTile->GetCellID(), detConf);
        if (i == 0){
          if (calib.GetBCCalib()){
            if(calib.GetBadChannel(aTile->GetCellID())>1) 
              mapNActiveLayers[chInLayer]= mapNActiveLayers[chInLayer]+1;
          } else {
            mapNActiveLayers[chInLayer]= mapNActiveLayers[chInLayer]+1;
          }
        }
        if (calib.GetBCCalib() && calib.GetBadChannel(aTile->GetCellID())>1){
          chargeTotChInLayer[chInLayer] = chargeTotChInLayer[chInLayer]+adc;
        } else if (!calib.GetBCCalib()){
          chargeTotChInLayer[chInLayer] = chargeTotChInLayer[chInLayer]+adc;
        }
      }
      int nPosTrigg  = 0;
      for (int k = 0; k < maxChannelPerLayer;k++){
        chargeTotChInLayer[k] = chargeTotChInLayer[k]/(double)mapNActiveLayers[k];
        if (chargeTotChInLayer[k] > minFracTriggThre* meanPedSign)
          nPosTrigg++;
      }
      hNPosTrigg->Fill(nPosTrigg);
      if (nPosTrigg == 0){
        continue;
        eventsNoClearTrigg++;
      }
    }
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++    
    for(int j=0; j<event.GetNTiles(); j++){
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // histo filling for CAEN specific things
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++      
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        long currCellID = aTile->GetCellID();
        int chInLayer       = setup->GetChannelInLayerFull(currCellID, detConf);
        double triggPrim    = -50.;
        bool localMuonTrigg = false;

        // read current tile
        ithSpectraTrigg=hSpectraTrigg.find(currCellID);
        double hgCorr = aTile->GetADCHigh()-calib.GetPedestalMeanH(currCellID);
        double lgCorr = aTile->GetADCLow()-calib.GetPedestalMeanL(currCellID);

        if (chargeTotChInLayer[chInLayer] > minFracTriggThre* meanPedSign){
          triggPrim = event.CalculateLocalMuonTrigg(calib, rand, currCellID, localTriggerTiles, avLGHGCorr, 2);
          aTile->SetLocalTriggerPrimitive(triggPrim);
          localMuonTrigg = event.InspectIfLocalMuonTrigg(currCellID, averageScalePerTile, factorMinTrigg, factorMaxTrigg);
        } else {
          aTile->SetLocalTriggerPrimitive(triggPrim);
        }
        
        if (triggPrim != -50.){
          hHGTileSum[chInLayer]->Fill(aTile->GetLocalTriggerPrimitive());
          
          if(ithSpectraTrigg!=hSpectraTrigg.end()){
            ithSpectraTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
          } else {
            RootOutputHist->cd("IndividualCellsTrigg");
            hSpectraTrigg[currCellID]=TileSpectra("mipTrigg",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraTrigg[currCellID].FillTrigger(aTile->GetLocalTriggerPrimitive());;
            RootOutput->cd();
          }
          // only fill tile spectra if 4 surrounding tiles on average are compatible with muon response
          if (localMuonTrigg){
            aTile->SetLocalTriggerBit(1);
            ithSpectraTrigg=hSpectraTrigg.find(currCellID);
            ithSpectraTrigg->second.FillSpectraCAEN(lgCorr,hgCorr);
            if (hgCorr > 3*calib.GetPedestalSigH(currCellID) && lgCorr > 3*calib.GetPedestalSigL(currCellID) && hgCorr < 3900 )
              ithSpectraTrigg->second.FillCorrCAEN(lgCorr,hgCorr);
          }
        }
        
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      // histo filling for HGCROC specific things & resetting of ped
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++        
      } else if (typeRO == ReadOut::Type::Hgcroc) {
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        long currCellID = aTile->GetCellID();
      
        //-------------------------------------------------------------------------------
        // possibly reevaluate waveform
        //-------------------------------------------------------------------------------
        if (GetHGCROCOptInteg() > 99){
          // pedestals
          double ped    = calib.GetPedestalMeanL(currCellID);
          double pedErr = calib.GetPedestalSigL(currCellID);
          if (ped == -1000){
            ped     = calib.GetPedestalMeanH(currCellID);
            pedErr  = calib.GetPedestalSigH(currCellID);
            if (ped == -1000){
              ped     = aTile->GetPedestal();
              pedErr  = 5;
            }
          }
          // reevaluate waveform
          waveform_builder->set_waveform(aTile->GetADCWaveform());
          waveform_builder->fit_with_average_ped(ped);
          aTile->SetIntegratedADC(waveform_builder->get_E());
          aTile->SetPedestal(waveform_builder->get_pedestal());
        }
        
        
        ithSpectraTrigg=hSpectraTrigg.find(aTile->GetCellID());
        // double adc = aTile->GetPedestal()+aTile->GetIntegratedADC();
        double adc = aTile->GetIntegratedADC();
        double tot = aTile->GetRawTOT();
        double toa = aTile->GetRawTOA();
        int chInLayer       = setup->GetChannelInLayerFull(currCellID, detConf);
        double triggPrim    = -50.;
        bool localMuonTrigg = false;
        if (chargeTotChInLayer[chInLayer] > minFracTriggThre* meanPedSign){
          triggPrim = event.CalculateLocalMuonTrigg(calib, rand, currCellID, localTriggerTiles, 0., 0);
          aTile->SetLocalTriggerPrimitive(triggPrim);
          localMuonTrigg = event.InspectIfLocalMuonTrigg(currCellID, averageScalePerTile, factorMinTrigg, factorMaxTrigg);
        } else {
          aTile->SetLocalTriggerPrimitive(triggPrim);
        }
        // estimate local muon trigger
        if (triggPrim != -50.){
          hHGTileSum[chInLayer]->Fill(aTile->GetLocalTriggerPrimitive());
        
          if(ithSpectraTrigg!=hSpectraTrigg.end()){
            ithSpectraTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
          } else {
            RootOutputHist->cd("IndividualCellsTrigg");
            hSpectraTrigg[currCellID]=TileSpectra("mipTrigg",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(),nSampleHGCROCInt, debug);
            hSpectraTrigg[currCellID].FillTrigger(aTile->GetLocalTriggerPrimitive());;
            RootOutput->cd();
          }
          // only fill tile spectra if 4 surrounding tiles on average are compatible with muon response
          if (localMuonTrigg){
            aTile->SetLocalTriggerBit(1);
            ithSpectraTrigg=hSpectraTrigg.find(aTile->GetCellID());
            ithSpectraTrigg->second.FillHGCROC(adc,toa,tot);
            
          }
        }
      }
    }
    RootOutput->cd();
    TdataOut->Fill();
  } // end loop over events
  TdataOut->Write();
  
  if (eventsNoClearTrigg > 0){
      std::cout << "*********************************************************" << std::endl;
      std::cout << "SKIPPED " << eventsNoClearTrigg << " as no clear trigger present" << std::endl;
      std::cout << "*********************************************************" << std::endl;
  }
  
  //==================================================================================
  // Monitoring histos for fits results of 2nd iteration 
  //==================================================================================
  RootOutputHist->cd();
  
  // monitoring trigger 
  TH2D* hmipTriggers              = new TH2D( "hmipTriggers","muon triggers; layer; brd channel; counts ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hmipTriggers->SetDirectory(0);
  TH2D* hSuppresionNoise          = new TH2D( "hSuppresionNoise","S/B noise region; layer; brd channel; S/B noise region",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hSuppresionNoise->SetDirectory(0);
  TH2D* hSuppresionSignal         = new TH2D( "hSuppresionSignal","S/B signal region; layer; brd channel; S/B signal region",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hSuppresionSignal->SetDirectory(0);

  // monitoring 2nd iteration mip fits
  TH2D* hspectraHGMaxVsLayer2nd   = new TH2D( "hspectraHGMaxVsLayer_2nd","Max High Gain; layer; brd channel; Max_{HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGMaxVsLayer2nd->SetDirectory(0);
  TH2D* hspectraHGFWHMVsLayer2nd   = new TH2D( "hspectraHGFWHMVsLayer_2nd","FWHM High Gain; layer; brd channel; FWHM_{HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGFWHMVsLayer2nd->SetDirectory(0);
  TH2D* hspectraHGLMPVVsLayer2nd   = new TH2D( "hspectraHGLMPVVsLayer_2nd","MPV High Gain; layer; brd channel; MPV_{HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGLMPVVsLayer2nd->SetDirectory(0);
  TH2D* hspectraHGLSigmaVsLayer2nd = new TH2D( "hspectraHGLSigmaVsLayer_2nd","Sigma Landau High Gain; layer; brd channel; #sigma_{L,HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGLSigmaVsLayer2nd->SetDirectory(0);
  TH2D* hspectraHGGSigmaVsLayer2nd = new TH2D( "hspectraHGGSigmaVsLayer_2nd","Sigma Gauss High Gain; layer; brd channel; #sigma_{G,HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGGSigmaVsLayer2nd->SetDirectory(0);
  TH2D* hspectraLGMaxVsLayer2nd   = new TH2D( "hspectraLGMaxVsLayer_2nd","Max High Gain; layer; brd channel; Max_{LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGMaxVsLayer2nd->SetDirectory(0);
  TH2D* hspectraLGFWHMVsLayer2nd   = new TH2D( "hspectraLGFWHMVsLayer_2nd","FWHM High Gain; layer; brd channel; FWHM_{LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGFWHMVsLayer2nd->SetDirectory(0);
  TH2D* hspectraLGLMPVVsLayer2nd   = new TH2D( "hspectraLGLMPVVsLayer_2nd","MPV High Gain; layer; brd channel; MPV_{LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGLMPVVsLayer2nd->SetDirectory(0);
  TH2D* hspectraLGLSigmaVsLayer2nd = new TH2D( "hspectraLGLSigmaVsLayer_2nd","Sigma Landau High Gain; layer; brd channel; #sigma_{L,LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGLSigmaVsLayer2nd->SetDirectory(0);
  TH2D* hspectraLGGSigmaVsLayer2nd = new TH2D( "hspectraLGGSigmaVsLayer_2nd","Sigma Gauss High Gain; layer; brd channel; #sigma_{G,LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGGSigmaVsLayer2nd->SetDirectory(0);

  TH1D* hMaxHG2nd             = new TH1D( "hMaxHG2nd","Max High Gain ;Max_{HG, 2^{nd}} (arb. units) ; counts ",
                                            2000, -0.5, 2000-0.5);
  hMaxHG2nd->SetDirectory(0);
  TH1D* hMaxLG2nd             = new TH1D( "hMaxLG2nd","Max High Gain ;Max_{LG, 2^{nd}} (arb. units) ; counts ",
                                            400, -0.5, 400-0.5);
  hMaxLG2nd->SetDirectory(0);

  TH2D* hHGscaleChi2VsLayer = new TH2D( "hHGscaleChi2VsLayer", "HG MiP fit #chi^{2}/NDF; layer; brd channel; #chi^{2}/ndf ",	
  setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5); // -EP
  hHGscaleChi2VsLayer->SetDirectory(0); 

  TH2D* hSNRTriggVsLayer = new TH2D( "hSNRTriggVsLayer", "HG Triggered S/N; layers; brd channel; SNR ",
                                setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5); // -EP
  hSNRTriggVsLayer->SetDirectory(0);

  //TH2D* hChi2VsNMipTrigg = new TH2D( "hChi2VsNMipTrigg", "HG MIP fit by stats; Number of MIP triggers; #chi^{2}/ndf; ", 50, 0, 10000, 80, 0, 20); // -EP
  //hChi2VsNMipTrigg->SetDirectory(0);

  // 2D beam profile -EP	
  int absMaxCols = setup->GetAbsMaxColumnsSetup(detConf);
  int absMaxRows = setup->GetAbsMaxRowsSetup(detConf);
  std::cout << "Outer dimensions: " << std::endl;
  std::cout << "\t x: " << setup->GetMinX() << " - " << setup->GetMaxX() << "\t" << setup->GetAbsMaxColumnsSetup(detConf)<< std::endl;
  std::cout << "\t y: " << setup->GetMinY() << " - " << setup->GetMaxY() << "\t" << setup->GetAbsMaxRowsSetup(detConf)<< std::endl;
  std::cout << "\t z: " << setup->GetMinZ() << " - " << setup->GetMaxZ() << "\t" << setup->GetNMaxLayer()+1<< std::endl;
    
  int thisbinxmax = setup->GetNMaxColumn()+1;	
  int thisbinymax = (int)(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  TH2D* hMipTriggXY = new TH2D( "hMipTriggXY", "MIP Triggers summed over layers; X (col); Y (row); Num triggers", absMaxCols, -0.5, absMaxCols-0.5, absMaxRows, -0.5, absMaxRows-0.5);
  hMipTriggXY->SetDirectory(0);

  // 3D beam profile -EP
  int absMaxLayers = (int)setup->GetNMaxLayer()+1;
  TH3D *hMipTriggXYZ = new TH3D( "hMipTriggXYZ", "MIP Triggers; X (col); Z (layer); Y (row); Num triggers", absMaxCols, -0.5, absMaxCols-0.5, absMaxLayers, -0.5, absMaxLayers-0.5, absMaxRows, -0.5, absMaxRows-0.5);
  hMipTriggXYZ->SetDirectory(0);

  TH2D* hMPVvsNoisePeak = new TH2D( "hMPVvsNoisePeak", "Signal to noise peak ADC; noise peak (ADC); MiP MPV (ADC); ", 20, -5, 10, 20, 0, 50); // -EP
  hMPVvsNoisePeak->SetDirectory(0);

  //TH1D* hPeakSeparation = new TH1D("hPeakSeparation", "Signal-noise peak separation; MPV - noise peak (ADC); counts", 35, 0, 35); // -EP
  //hPeakSeparation->SetDirectory(0);


  //==================================================================================
  // Fitting 2nd iteration for mip fits
  //==================================================================================
  currCells = 0;
  if ( debug > 0)
    std::cout << "============================== starting fitting 2nd iteration" << std::endl;
  
  // define CalibSummary object for this run -EP
  CalibSummary tileSum = CalibSummary(calib.GetRunNumber(), calib.GetRunNumber(), calib.GetVop(), it->second.pdg );
  tileSum.SetLabel(tileSum.GetLabelLegend( it->second,  0));
  
  for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){ // loop over spectra for 2nd iteration
    if (currCells%20 == 0 && currCells > 0 && debug > 0)
      std::cout << "============================== cell " <<  currCells << " / " << hSpectraTrigg.size() << " cells" << std::endl;
    currCells++;
    // reset parameters & errors
    for (int p = 0; p < 6; p++){
      parameters[p]   = 0;
      parErrAndRes[p] = 0;
    }
    // fit MIP for CAEN HG/ HGCROC ADC 
    isGood=ithSpectraTrigg->second.FitMipHG(parameters, parErrAndRes, debug, yearData, false, calib.GetVov(), averageScale);

    long cellID = ithSpectraTrigg->second.GetCellID();
    tileSum.Fill(ithSpectraTrigg->second.GetCalib()); // fill tileSum with this tile's TileCalib -EP

    // fill cross-check histos
    double redChi2  = parErrAndRes[4] / parErrAndRes[5]; // chi2/ndf
    int layer       = setup->GetLayer(cellID);
    int chInLayer   = setup->GetChannelInLayerFull(cellID, detConf);
    int row					= setup->GetRow(cellID);
    int col					= setup->GetColumn(cellID);
    int mod					= setup->GetModule(cellID);
    int bin2D       = hspectraHGMeanVsLayer->FindBin(layer,chInLayer);
    
    double pedSigHG = calib.GetPedestalSigH(cellID);
    double maxBin   = 0;
    if (typeRO == ReadOut::Type::Caen){ 
      maxBin   = 3800;
    } else {
      maxBin   = 1024;
    }

    
    Int_t binNLow   = ithSpectraTrigg->second.GetHG()->FindBin(-1*pedSigHG);
    Int_t binNHigh  = ithSpectraTrigg->second.GetHG()->FindBin(3*pedSigHG);
    Int_t binSHigh  = ithSpectraTrigg->second.GetHG()->FindBin(maxBin);
    
    double S_NoiseR = ithSpectraTrigg->second.GetHG()->Integral(binNLow, binNHigh);
    double S_SigR   = ithSpectraTrigg->second.GetHG()->Integral(binNHigh, binSHigh);
    
    ithSpectra      = hSpectra.find(cellID);
    double B_NoiseR = ithSpectra->second.GetHG()->Integral(binNLow , binNHigh);
    double B_SigR   = ithSpectra->second.GetHG()->Integral(binNHigh, binSHigh);
    
    double SB_NoiseR  = (B_NoiseR != 0.) ? S_NoiseR/B_NoiseR : 0;
    double SB_SigR    = (B_SigR != 0.) ? S_SigR/B_SigR : 0;
    
    double SNR_trigg = (S_NoiseR != 0.) ? S_SigR/S_NoiseR : 0;

    hmipTriggers->SetBinContent(bin2D, ithSpectraTrigg->second.GetHG()->GetEntries());
    hSuppresionNoise->SetBinContent(bin2D, SB_NoiseR);
    hSuppresionSignal->SetBinContent(bin2D, SB_SigR);
    hSNRTriggVsLayer->SetBinContent(bin2D, SNR_trigg);

    // get 2D and 3D beam profiles 
    int thisbinx = setup->GetAbsColumn(cellID, detConf)+1; // the +1s are due to the 0th bin in root being underflow
    int thisbiny = setup->GetAbsRow(cellID, detConf) +1;
    int thisbinz = layer + 1;

    int numMipTrig = ithSpectraTrigg->second.GetHG()->GetEntries();
    hMipTriggXY->SetBinContent(thisbinx, thisbiny, hMipTriggXY->GetBinContent(thisbinx, thisbiny) + numMipTrig);
    hMipTriggXYZ->SetBinContent(thisbinx, thisbinz, thisbiny, numMipTrig);

    // estimate separation between noise and mip peaks
    //double peaksep = parameters[1]-ithSpectraTrigg->second.GetMaxXInRangeHG(-1*pedSigHG, 3*pedSigHG); 

    if (isGood){
      // get uncertainty on HG Max
      double rel_err_L_MPV = parErrAndRes[1]/parameters[1]; // Landau MPV error / MPV
      double sigma_Max = rel_err_L_MPV * parameters[4]; // relative MPV err * Max ADC value
      hspectraHGMaxVsLayer2nd->SetBinContent(bin2D, parameters[4]);
      hspectraHGMaxVsLayer2nd->SetBinError(bin2D, sigma_Max);
      hMPVvsNoisePeak->Fill(ithSpectraTrigg->second.GetMaxXInRangeHG(-1*pedSigHG, 3*pedSigHG), parameters[1]);
      hHGscaleChi2VsLayer->SetBinContent(bin2D, redChi2);	
      hspectraHGFWHMVsLayer2nd->SetBinContent(bin2D, parameters[5]);
      hspectraHGLMPVVsLayer2nd->SetBinContent(bin2D, parameters[1]);
      hspectraHGLMPVVsLayer2nd->SetBinError(bin2D, parErrAndRes[1]);
      hspectraHGLSigmaVsLayer2nd->SetBinContent(bin2D, parameters[0]);
      hspectraHGLSigmaVsLayer2nd->SetBinError(bin2D, parErrAndRes[0]);
      hspectraHGGSigmaVsLayer2nd->SetBinContent(bin2D, parameters[3]);
      hspectraHGGSigmaVsLayer2nd->SetBinError(bin2D, parErrAndRes[3]);
      hMaxHG2nd->Fill(parameters[4]);
    }
    // fit MIP for CAEN LG
    if (typeRO == ReadOut::Type::Caen) {
      // reset parameters & errors
      for (int p = 0; p < 6; p++){
        parameters[p]   = 0;
        parErrAndRes[p] = 0;
      }
      // fit MIP for CAEN LG
      isGood=ithSpectraTrigg->second.FitMipLG(parameters, parErrAndRes, debug, yearData, false, calib.GetVov(),1);
      /// fill cross-check histos
      if (isGood){
        hspectraLGMaxVsLayer2nd->SetBinContent(bin2D, parameters[4]);
        hspectraLGFWHMVsLayer2nd->SetBinContent(bin2D, parameters[5]);
        hspectraLGLMPVVsLayer2nd->SetBinContent(bin2D, parameters[1]);
        hspectraLGLMPVVsLayer2nd->SetBinError(bin2D, parErrAndRes[1]);
        hspectraLGLSigmaVsLayer2nd->SetBinContent(bin2D, parameters[0]);
        hspectraLGLSigmaVsLayer2nd->SetBinError(bin2D, parErrAndRes[0]);
        hspectraLGGSigmaVsLayer2nd->SetBinContent(bin2D, parameters[3]);
        hspectraLGGSigmaVsLayer2nd->SetBinError(bin2D, parErrAndRes[3]);
        hMaxLG2nd->Fill(parameters[4]);
      }
    }
  } // end loop over spectra that passed trigger selection (2nd iteration)
  if ( debug > 0)
    std::cout << "============================== done fitting 2nd iteration" << std::endl;
  
  //==================================================================================
  // Summarize fitting success & average scales
  //==================================================================================    
  int actCh2nd = 0;
  double averageScaleUpdated    = calib.GetAverageScaleHigh(actCh2nd);
  
  int actChAalt                  = 0;
  double averageNTilesA          = 0.;
  double averageScaleUpPerTile   = calib.GetAverageScaleHighPerSingleLayer(actChAalt, averageNTilesA);

  
  double meanFWHMHGUpdated      = calib.GetAverageScaleWidthHigh();
  double averageScaleLowUpdated = 0.;
  double meanFWHMLGUpdated      = 0.;
  if (typeRO == ReadOut::Type::Caen){
    averageScaleLowUpdated = calib.GetAverageScaleLow();
    meanFWHMLGUpdated      = calib.GetAverageScaleWidthLow();
  }
  
  if (typeRO == ReadOut::Type::Caen) {
    std::cout << "average 1st iteration HG mip: " << averageScale << "\t act. channels: " <<   actCh1st << std::endl;
    std::cout << "average 2nd iteration  HG mip: " << averageScaleUpdated << "\t LG mip: " << averageScaleLowUpdated << "\t act. channels: " <<   actCh2nd << std::endl;
  } else {
    std::cout << "average input mip: " << averageScale << " per tile mip: "<< averageScalePerTile << "\t act. ch: "<< actCh1st << "\t av tiles/seg "<< averageNTilesI << std::endl;
    std::cout << "average updated mip: " << averageScaleUpdated << " per tile mip: "<< averageScaleUpPerTile << "\t act. ch: "<< actCh2nd<< "\t av tiles/seg "<< averageNTilesA << std::endl;    
  }
  RootOutput->cd();
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }

  //==================================================================================
  // Write tree objects and calibs to tree output root file
  //==================================================================================
  TcalibOut->Fill();
  TcalibOut->Write();
  // close tree output root file
  RootOutput->Close();

  //==================================================================================
  // Write histos to histo output root file
  //==================================================================================
  // write spectra for individual cells
  RootOutputHist->cd("IndividualCells");
    for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
      ithSpectra->second.Write(true);
    }
  // write spectra for individual cells with trigger requirement
  RootOutputHist->cd("IndividualCellsTrigg");
    for(ithSpectra=hSpectraTrigg.begin(); ithSpectra!=hSpectraTrigg.end(); ++ithSpectra){
      ithSpectra->second.Write(true);
    }
  // write summary histograms
  RootOutputHist->cd();
    hMeanPedHGvsCellID->Write();
    hMeanPedHG->Write();
    hNPosTrigg->Write();
    
    hspectraHGMeanVsLayer->Write();
    hspectraHGSigmaVsLayer->Write();
    hspectraHGMaxVsLayer1st->Write();
    hspectraHGFWHMVsLayer1st->Write();
    hspectraHGLMPVVsLayer1st->Write();
    hspectraHGLSigmaVsLayer1st->Write();
    hspectraHGGSigmaVsLayer1st->Write();
    hMaxHG1st->Write();
    
    
    hspectraHGMaxVsLayer2nd->Write();
    hspectraHGFWHMVsLayer2nd->Write();
    hspectraHGLMPVVsLayer2nd->Write();
    hspectraHGLSigmaVsLayer2nd->Write();
    hspectraHGGSigmaVsLayer2nd->Write();
    hMaxHG2nd->Write();

    hHGscaleChi2VsLayer->Write();
    //hChi2VsNMipTrigg->Write();	
    hMPVvsNoisePeak->Write();
    hSNRTriggVsLayer->Write();
    //hPeakSeparation->Write();
    hMipTriggXY->Write();
    hMipTriggXYZ->Write();
    // CAEN specific histos
    if (typeRO == ReadOut::Type::Caen) {
      hMeanPedLGvsCellID->Write();
      hMeanPedLG->Write();
      hspectraLGMeanVsLayer->Write();
      hspectraLGSigmaVsLayer->Write();
      hLGHGCorrVsLayer->Write();
      hLGHGCorrOffsetVsLayer->Write();
      hHGLGCorrVsLayer->Write();
      hHGLGCorrOffsetVsLayer->Write();
      hLGHGCorr->Write();
      hHGLGCorr->Write();
      hspectraLGMaxVsLayer2nd->Write();
      hspectraLGFWHMVsLayer2nd->Write();
      hspectraLGLMPVVsLayer2nd->Write();
      hspectraLGLSigmaVsLayer2nd->Write();
      hspectraLGGSigmaVsLayer2nd->Write();
      hMaxLG2nd->Write();
    }
    // trigger effectiveness summary histos
    for (int c = 0; c< maxChannelPerLayer; c++)
      if (hHGTileSum[c]) hHGTileSum[c]->Write();
    hmipTriggers->Write();
    hSuppresionNoise->Write();
    hSuppresionSignal->Write();
  // fill calib tree & write it
  // close open root files
  RootOutputHist->Write();
  RootOutputHist->Close();
  // close input root file
  RootInput->Close();

  //==================================================================================
  // Set up general plotting variables
  //==================================================================================    
  // create directory for plot output
  TString outputDirPlots = GetPlotOutputDir();
  gSystem->Exec("mkdir -p "+outputDirPlots);
  
  
  Double_t textSizeRel = 0.035;
  StyleSettingsBasics("pdf");
  SetPlotStyle();
  //==================================================================================
  // Create canvases for channel overview plotting
  //==================================================================================
  TCanvas* canvas1DSimple = new TCanvas("canvas1DSimple","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas1DSimple, 0.08, 0.03, 0.03, 0.07);
  PlotSimple1D(canvas1DSimple, hNPosTrigg, -10000, maxChannelPerLayer, textSizeRel, Form("%s/NPosTriggers.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);        


  TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);  
  canvas2DCorr->SetLogz(0);
  PlotSimple2D( canvas2DCorr, hspectraHGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGSigmaVsLayer,-10000, -10000, textSizeRel, Form("%s/HG_NoiseSigma.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1,  kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGMaxVsLayer1st, -10000, -10000, textSizeRel, Form("%s/HG_MaxMip_1st.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT Max_{HG} #GT = %.1f", averageScale));
  PlotSimple2D( canvas2DCorr, hspectraHGFWHMVsLayer1st, -10000, -10000, textSizeRel, Form("%s/HG_FWHMMip_1st.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT FWHM_{HG} #GT = %.1f", meanFWHMHG));
  PlotSimple2D( canvas2DCorr, hspectraHGLMPVVsLayer1st, -10000, -10000, textSizeRel, Form("%s/HG_LandMPVMip_1st.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGLSigmaVsLayer1st, -10000, -10000, textSizeRel, Form("%s/HG_LandSigMip_1st.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGGSigmaVsLayer1st, -10000, -10000, textSizeRel, Form("%s/HG_GaussSigMip_1st.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGMaxVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/HG_MaxMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT Max_{HG} #GT = %.1f", averageScaleUpdated));
  PlotSimple2D( canvas2DCorr, hspectraHGFWHMVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/HG_FWHMMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT FWHM_{HG} #GT = %.1f", meanFWHMHGUpdated));
  PlotSimple2D( canvas2DCorr, hspectraHGLMPVVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/HG_LandMPVMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGLSigmaVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/HG_LandSigMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGGSigmaVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/HG_GaussSigMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hSNRTriggVsLayer, -10000, -10000, textSizeRel, Form("%s/SNRTriggVsLayer.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hHGscaleChi2VsLayer, -10000, -10000, textSizeRel, Form("%s/HGscaleChi2VsLayer.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hMipTriggXY, -10000, -10000, textSizeRel, Form("%s/MipTriggXY.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  canvas2DCorr->SetLogz(1);
  TString drawOpt = "colz";
  if (yearData == 2023)
    drawOpt = "colz,text";
  PlotSimple2D( canvas2DCorr, hmipTriggers, -10000, -10000, textSizeRel, Form("%s/MuonTriggers.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, drawOpt, true, Form( "evt. collected = %d", evts));
  PlotSimple2D( canvas2DCorr, hSuppresionNoise, -10000, -10000, textSizeRel, Form("%s/SuppressionNoise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, drawOpt, true);
  PlotSimple2D( canvas2DCorr, hSuppresionSignal, -10000, -10000, textSizeRel, Form("%s/SuppressionSignal.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, drawOpt, true);
  
  canvas2DCorr->SetLogz(0);
  
  if (typeRO == ReadOut::Type::Caen) {
    PlotSimple2D( canvas2DCorr, hspectraLGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_NoiseSigma.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGMaxVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/LG_MaxMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT Max_{LG} #GT = %.1f", averageScaleLowUpdated));
    PlotSimple2D( canvas2DCorr, hspectraLGFWHMVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/LG_FWHMMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT FWHM_{LG} #GT = %.1f", meanFWHMLGUpdated));
    PlotSimple2D( canvas2DCorr, hspectraLGLMPVVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/LG_LandMPVMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGLSigmaVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/LG_LandSigMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGGSigmaVsLayer2nd, -10000, -10000, textSizeRel, Form("%s/LG_GaussSigMip_2nd.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);

    PlotSimple2D( canvas2DCorr, hLGHGCorrVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_HG_Corr.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kTRUE, "colz", true, Form( "#LT a_{LGHG} #GT = %.1f", avLGHGCorr));
    PlotSimple2D( canvas2DCorr, hLGHGCorrOffsetVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_HG_CorrOffset.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kTRUE, "colz", true, Form( "#LT b_{LGHG} #GT = %.1f", avLGHGOffCorr));
    PlotSimple2D( canvas2DCorr, hHGLGCorrVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_LG_Corr.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kTRUE, "colz", true, Form( "#LT a_{HGLG} #GT = %.1f", avHGLGCorr));
    PlotSimple2D( canvas2DCorr, hHGLGCorrOffsetVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_LG_CorrOffset.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kTRUE, "colz", true, Form( "#LT b_{HGLG} #GT = %.1f", avHGLGOffCorr));
  }

  // Print calib info
  calib.PrintGlobalInfo();  
  // setup plotting ranges
  Int_t textSizePixel = 30;
  Double_t minSpec = -100;
  Double_t maxHG = ReturnMipPlotRangeDepVov(calib.GetVov(),true, typeRO)*nSampleHGCROCInt;
  Double_t maxLG = ReturnMipPlotRangeDepVov(calib.GetVov(),false, typeRO);
  std::cout << "plotting single layers" << std::endl;
  Double_t maxTriggPPlot = maxHG*2;
  if (typeRO != ReadOut::Type::Caen){
    maxTriggPPlot = 150;
    minSpec = -20;
  }

  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // Single layer plotting
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  MultiCanvas panelPlot(detConf, "MipExt");
  bool init1D = panelPlot.Initialize(1);
  MultiCanvas panelPlot2D(detConf, "MipExt2D");
  bool init2D = panelPlot2D.Initialize(2);
    
  std::cout << "plotting single layers" << std::endl;
  if (ExtPlot > 0){
    panelPlot.PlotMipWithFits( hSpectra, hSpectraTrigg, 1, minSpec, maxHG, 1.2, 
                               Form("%s/MIP_HG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
    panelPlot.PlotTriggerPrim( hSpectraTrigg, averageScalePerTile, factorMinTrigg, factorMaxTrigg, 0, maxTriggPPlot, 1.2,
                             Form("%s/TriggPrimitive" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);

    if (typeRO == ReadOut::Type::Caen) {
      panelPlot.PlotMipWithFits( hSpectra, hSpectraTrigg, 0, minSpec, maxLG, 1.2, 
                                 Form("%s/MIP_LG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      panelPlot2D.PlotCorrWithFits( hSpectra, 0, -20, 800, 0., 3900,
                                    Form("%s/LGHG_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
    }
  }
  if (ExtPlot > 1 && typeRO == ReadOut::Type::Caen){
      panelPlot2D.PlotCorrWithFits( hSpectra, 1, minSpec, 4000, 0, 340,
                                    Form("%s/HGLG_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
  }
  std::cout << "done plotting" << std::endl;

  return true;
} // end Analyses::GetScaling()

//***********************************************************************************************
//*********************** improved scaling calculation function *********************************
//***********************************************************************************************
bool Analyses::GetImprovedScaling(void){
  std::cout<<"GetImprovedScaling"<<std::endl;
  
  // read full run list
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  // create tileSpectra objects
  std::map<int,TileSpectra> hSpectra;
  std::map<int,TileSpectra> hSpectraTrigg;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int, TileSpectra>::iterator ithSpectraTrigg;
  
  // create output file for histos
  if (!CreateOutputRootHistFile()) return false;
   
  // setup general fitting options 
  ROOT::Math::MinimizerOptions::SetDefaultMinimizer("Minuit2", "Migrad");
  
  // reading first event in tree to extract runnumber & RO-type
  TdataIn->GetEntry(0);
  int evts=TdataIn->GetEntries();
  Int_t runNr           = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  
  // reading calib from file
  TcalibIn->GetEntry(0);
  //==================================================================================
  // extract spectra per tile from event tree
  //==================================================================================
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  // read run numbers from calib tree
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  // Get run info object
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  // set year of data taking in case adjustments are necessary
  SetYear(it->second.year);
  
  // setup trigger sel
  double factorMinTrigg   = 0.8;
  double factorMaxTrigg   = 2.5;
  
  if (  typeRO == ReadOut::Type::Caen ){
    if (yearData == 2023){
      factorMinTrigg    = 0.9;
      factorMaxTrigg    = 2.;
    } 
  } else if (  typeRO == ReadOut::Type::Hgcroc ){
    if (yearData == 2024){
      factorMinTrigg    = 0.5;
    } else if (yearData == 2025){
      factorMinTrigg    = 0.5;
    } else if (yearData == 2026){
      factorMinTrigg    = 0.8;
      if (nSampleHGCROCInt == 3)
        factorMinTrigg    = 0.4;
      else if (nSampleHGCROCInt == 5)
        factorMinTrigg    = 0.4;
    }
  }
  std::cout << "trigger limits set to: " << factorMinTrigg <<"\t" << factorMaxTrigg << std::endl;

  
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->mkdir("IndividualCellsTrigg");
  RootOutputHist->cd("IndividualCellsTrigg");  

  // find detector config for plotting
  DetConf::Type detConf   = setup->GetDetectorConfig();
  
  
  int evtDeb = 5000;
  if (typeRO != ReadOut::Type::Caen){
    evtDeb = 2500;    
  }
  
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }

  //=============================================================================================
  // Setup general variables for analysis
  //=============================================================================================
  int actCh1st                = 0;
  double averageScale         = calib.GetAverageScaleHigh(actCh1st);
  int actChalt                = 0;
  double averageNTiles        = 0.;
  double averageScalePerTile  = calib.GetAverageScaleHighPerSingleLayer(actChalt, averageNTiles);
  // variable per single tile for possible summed output
  double avLGHGCorr           = calib.GetAverageLGHGCorr();
  double avLGHGCorrOff        = calib.GetAverageLGHGCorrOff();
  
  int actCh1stL                = 0;
  double averageScaleL        = 0;
  int actChaltL               = 0;
  double averageNTilesL       = 0.;
  double averageLScalePerTile = 0.;
  if (typeRO == ReadOut::Type::Caen){
    averageScaleL        = calib.GetAverageScaleLow(actCh1stL);
    averageLScalePerTile = calib.GetAverageScaleLowPerSingleLayer(actChaltL, averageNTilesL);
  }
  // print out key calib variables
  if (typeRO == ReadOut::Type::Caen){
    std::cout << "average HG mip: " << averageScale << "\t per tile: " << averageScalePerTile<< "\t active ch: "<< actCh1st<< std::endl;
    std::cout << "average LG mip: " << averageScaleL <<"\t per tile: " << averageLScalePerTile<< "\t active ch: "<< actCh1stL<< std::endl;
  } else if (typeRO == ReadOut::Type::Hgcroc){
    std::cout << "average HG mip: " << averageScale << "\t per tile: " << averageScalePerTile << "\t active ch: "<< actCh1st<< "\t average Ntiles for calib: "<< averageNTiles << std::endl;
  }
  
  // Set correct calib scale for trigger eval
  double calibScale           = 0;
  if (typeRO == ReadOut::Type::Caen ){
    // LG scale as evaluated from fits
    if (calibOption == 0){
      calibScale  = averageLScalePerTile;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all LG evaluated fits, averages is: " << calibScale << std::endl;
    // LG scale calc from HG
    } else if (calibOption == 1){
      calibScale  = (averageScalePerTile-avLGHGCorrOff)/avLGHGCorr;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all HG evaluated fits and calculates LG equivalent, averages is: " << calibScale << std::endl;
    // HG scale as evaluated from fits
    } else if (calibOption >= 2){
      calibScale  = averageScalePerTile;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all HG evaluated fits, averages is: " << calibScale << std::endl;
    } else {
      std::cout << "This calib option is unknown: " << calibOption << " *************** ABORTING!!!!" << std::endl;
      return false;
    }
  } else {
    calibScale  = averageScalePerTile;
    std::cout << " Calibrating using average ADC max fits, averages is: " << calibScale << std::endl;
  }

  //==================================================================================
  // process events from tree for mip fitting
  //==================================================================================
  for(int i=0; i<maxEvents; i++){
    TdataIn->GetEntry(i);
    if (i%evtDeb == 0 && i > 0 && debug > 0) std::cout << "Reading " <<  i << " / " << maxEvents << " events" << std::endl;
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // process tiles in event
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++    
    for(int j=0; j<event.GetNTiles(); j++){
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // CAEN treatment
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        long currCellID = aTile->GetCellID();
        
        // read current tile
        ithSpectraTrigg=hSpectraTrigg.find(currCellID);
        double hgCorr = aTile->GetADCHigh()-calib.GetPedestalMeanH(currCellID);
        double lgCorr = aTile->GetADCLow()-calib.GetPedestalMeanL(currCellID);

        // estimate local muon trigger
        bool localMuonTrigg = event.InspectIfLocalMuonTrigg(currCellID, calibScale, factorMinTrigg, factorMaxTrigg);
        
        if(ithSpectraTrigg!=hSpectraTrigg.end()){
          ithSpectraTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
        } else {
          RootOutputHist->cd("IndividualCellsTrigg");
          hSpectraTrigg[currCellID]=TileSpectra("mipTrigg",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(),nSampleHGCROCInt,debug);
          hSpectraTrigg[currCellID].FillTrigger(aTile->GetLocalTriggerPrimitive());;
          RootOutput->cd();
        }
        
        ithSpectra=hSpectra.find(currCellID);
        if (ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillSpectraCAEN(lgCorr,hgCorr);
          if (hgCorr > 3*calib.GetPedestalSigH(currCellID) && lgCorr > 3*calib.GetPedestalSigL(currCellID) && hgCorr < 3900 )
            ithSpectra->second.FillCorrCAEN(lgCorr,hgCorr);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[currCellID]=TileSpectra("mip1st",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(),nSampleHGCROCInt, debug);
          hSpectra[currCellID].FillSpectraCAEN(lgCorr,hgCorr);;
          if (hgCorr > 3*calib.GetPedestalSigH(currCellID) && lgCorr > 3*calib.GetPedestalSigL(currCellID && hgCorr < 3900) )
            hSpectra[currCellID].FillCorrCAEN(lgCorr,hgCorr);;

          RootOutput->cd();
        }
        
        // only fill tile spectra if 4 surrounding tiles on average are compatible with muon response
        if (localMuonTrigg){
          aTile->SetLocalTriggerBit(1);
          ithSpectraTrigg=hSpectraTrigg.find(aTile->GetCellID());
          ithSpectraTrigg->second.FillSpectraCAEN(lgCorr,hgCorr);
          if (hgCorr > 3*calib.GetPedestalSigH(currCellID) && lgCorr > 3*calib.GetPedestalSigL(currCellID) && hgCorr < 3900 )
            ithSpectraTrigg->second.FillCorrCAEN(lgCorr,hgCorr);
        }
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
      // HGCROC treatment
      //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      } else if (typeRO == ReadOut::Type::Hgcroc) {
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
        long currCellID = aTile->GetCellID();

        ithSpectraTrigg=hSpectraTrigg.find(currCellID);
        // double adc = aTile->GetPedestal()+aTile->GetIntegratedADC();
        double adc = aTile->GetIntegratedADC();
        double tot = aTile->GetRawTOT();
        double toa = aTile->GetRawTOA();
        
        // estimate local muon trigger
        bool localMuonTrigg = event.InspectIfLocalMuonTrigg(currCellID, calibScale, factorMinTrigg, factorMaxTrigg);
        
        if(ithSpectraTrigg!=hSpectraTrigg.end()){
          ithSpectraTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
        } else {
          RootOutputHist->cd("IndividualCellsTrigg");
          hSpectraTrigg[currCellID]=TileSpectra("mipTrigg",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt,debug);
          hSpectraTrigg[currCellID].FillTrigger(aTile->GetLocalTriggerPrimitive());;
          RootOutput->cd();
        }

        ithSpectra=hSpectra.find(currCellID);
        if (ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillHGCROC(adc, toa, tot);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[currCellID]=TileSpectra("mip1st",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[currCellID].FillHGCROC(adc, toa, tot);
          RootOutput->cd();
        }
        
        // only fill tile spectra if 4 surrounding tiles on average are compatible with muon response
        if (localMuonTrigg){
          aTile->SetLocalTriggerBit(1);
          ithSpectraTrigg=hSpectraTrigg.find(currCellID);
          ithSpectraTrigg->second.FillHGCROC(adc, toa, tot);
        }
      }
    }
    RootOutput->cd();
    // fill tree
    if(!NoEventTreeWrite) TdataOut->Fill();
  }
  // write tree
  if(!NoEventTreeWrite) TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  //==================================================================================
  // Monitoring histos for fits results 
  //==================================================================================
  RootOutputHist->cd();
  int maxChannelPerLayer             = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod    = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);

  // monitoring trigger 
  TH2D* hmipTriggers              = new TH2D( "hmipTriggers","muon triggers; layer; brd channel; counts ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hmipTriggers->SetDirectory(0);
  TH2D* hSuppresionNoise          = new TH2D( "hSuppresionNoise","S/B noise region; layer; brd channel; S/B noise region",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hSuppresionNoise->SetDirectory(0);
  TH2D* hSuppresionSignal         = new TH2D( "hSuppresionSignal","S/B signal region; layer; brd channel; S/B signal region",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hSuppresionSignal->SetDirectory(0);

  // monitoring 2nd iteration mip fits
  TH2D* hspectraHGMaxVsLayer   = new TH2D( "hspectraHGMaxVsLayer","Max High Gain; layer; brd channel; Max_{HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGMaxVsLayer->SetDirectory(0);
  TH2D* hspectraHGFWHMVsLayer   = new TH2D( "hspectraHGFWHMVsLayer","FWHM High Gain; layer; brd channel; FWHM_{HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGFWHMVsLayer->SetDirectory(0);
  TH2D* hspectraHGLMPVVsLayer   = new TH2D( "hspectraHGLMPVVsLayer","MPV High Gain; layer; brd channel; MPV_{HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGLMPVVsLayer->SetDirectory(0);
  TH2D* hspectraHGLSigmaVsLayer = new TH2D( "hspectraHGLSigmaVsLayer","Sigma Landau High Gain; layer; brd channel; #sigma_{L,HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGLSigmaVsLayer->SetDirectory(0);
  TH2D* hspectraHGGSigmaVsLayer = new TH2D( "hspectraHGGSigmaVsLayer","Sigma Gauss High Gain; layer; brd channel; #sigma_{G,HG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGGSigmaVsLayer->SetDirectory(0);
  TH2D* hspectraLGMaxVsLayer   = new TH2D( "hspectraLGMaxVsLayer","Max High Gain; layer; brd channel; Max_{LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGMaxVsLayer->SetDirectory(0);
  TH2D* hspectraLGFWHMVsLayer   = new TH2D( "hspectraLGFWHMVsLayer","FWHM High Gain; layer; brd channel; FWHM_{LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGFWHMVsLayer->SetDirectory(0);
  TH2D* hspectraLGLMPVVsLayer   = new TH2D( "hspectraLGLMPVVsLayer","MPV High Gain; layer; brd channel; MPV_{LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGLMPVVsLayer->SetDirectory(0);
  TH2D* hspectraLGLSigmaVsLayer = new TH2D( "hspectraLGLSigmaVsLayer","Sigma Landau High Gain; layer; brd channel; #sigma_{L,LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGLSigmaVsLayer->SetDirectory(0);
  TH2D* hspectraLGGSigmaVsLayer = new TH2D( "hspectraLGGSigmaVsLayer","Sigma Gauss High Gain; layer; brd channel; #sigma_{G,LG, 2^{nd}} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGGSigmaVsLayer->SetDirectory(0);

  TH1D* hRatioMaxLGCalcLG             = new TH1D( "hRatioMaxLGCalcLG","Max_{LG Calc}/Max_{LG} ;Max_{LG Calc}/Max_{LG} ; counts ",
                                            200, 0, 2);
  hRatioMaxLGCalcLG->SetDirectory(0);
  TH1D* hRatioMaxLGCalcAlterLG             = new TH1D( "hRatioMaxLGCalcAlterLG","Max_{LG Calc alter}/Max_{LG} ;Max_{LG Calc}/Max_{LG} ; counts ",
                                            200, 0, 2);
  hRatioMaxLGCalcAlterLG->SetDirectory(0);
  TH1D* hRatioMaxLGHG             = new TH1D( "hRatioMaxLGHG","Max Low Gain/ Max High Gain ;Max_{LG}/ Max_{HG} ; counts ",
                                            400, 0, 1);
  hRatioMaxLGHG->SetDirectory(0);

  
  TH2D* hHGscaleChi2VsLayer = new TH2D( "hHGscaleChi2VsLayer", "HG MIP fit #chi^{2}/NDF; layer; brd channel; #chi^{2}/ndf ", 
                                    setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5); // -EP
  hHGscaleChi2VsLayer->SetDirectory(0); 

  TH2D* hSNRTriggVsLayer = new TH2D( "hSNRTriggVsLayer", "HG Triggered S/N; layers; brd channel; SNR ", 
                                    setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5); // -EP
  hSNRTriggVsLayer->SetDirectory(0);

  //TH2D* hChi2VsNMipTrigg = new TH2D( "hChi2VsNMipTrigg", "HG MiP fit by stats; Number of MIP triggers; #chi^{2}/ndf; ", 50, 0, 10000, 80, 0, 20); // -EP
  //hChi2VsNMipTrigg->SetDirectory(0);

  //TH1D *hSNRTrigg = new TH1D("hSNRTrigg", "Signal to Noise Ratio; SNR; counts", 100, 0, 50); // -EP
  //hSNRTrigg->SetDirectory(0);

  // 2D beam profile -EP 
  int absMaxCols = setup->GetAbsMaxColumnsSetup(detConf);
  int absMaxRows = setup->GetAbsMaxRowsSetup(detConf);
  std::cout << "Outer dimensions: " << std::endl;
  std::cout << "\t x: " << setup->GetMinX() << " - " << setup->GetMaxX() << "\t" << setup->GetAbsMaxColumnsSetup(detConf)<< std::endl;
  std::cout << "\t y: " << setup->GetMinY() << " - " << setup->GetMaxY() << "\t" << setup->GetAbsMaxRowsSetup(detConf)<< std::endl;
  std::cout << "\t z: " << setup->GetMinZ() << " - " << setup->GetMaxZ() << "\t" << setup->GetNMaxLayer()+1<< std::endl;
  
  TH2D* hMipTriggXY = new TH2D( "hMipTriggXY", "MIP Triggers summed over layers; X (col); Y (row); Num triggers", absMaxCols, -0.5, absMaxCols-0.5, absMaxRows, -0.5, absMaxRows-0.5);
  hMipTriggXY->SetDirectory(0);

  // 3D beam profile -EP
  int absMaxLayers = (int)setup->GetNMaxLayer()+1;
  TH3D *hMipTriggXYZ = new TH3D( "hMipTriggXYZ", "MIP Triggers; X (col); Z (layer); Y (row); Num triggers", absMaxCols, -0.5, absMaxCols-0.5, absMaxLayers, -0.5, absMaxLayers-0.5, absMaxRows, -0.5, absMaxRows-0.5);
  hMipTriggXYZ->SetDirectory(0);

  TH2D* hMPVvsNoisePeak = new TH2D( "hMPVvsNoisePeak", "Signal to noise peak ADC; noise peak (ADC); MIP MPV (ADC); ", 20, -5, 10, 20, 0, 50); // -EP
  hMPVvsNoisePeak->SetDirectory(0);

  //TH1D* hPeakSeparation = new TH1D("hPeakSeparation", "Signal-noise peak separation; MPV - noise peak (ADC); counts", 35, 0, 35); // -EP
  ///hPeakSeparation->SetDirectory(0);

  //==================================================================================
  // mip fitting spectra for each cell
  //==================================================================================
  int currCells = 0;
  double* parameters    = new double[6];
  double* parErrAndRes  = new double[6];
  bool isGood;
  double meanSB_NoiseR  = 0;
  double meanSB_SigR    = 0;
  if ( debug > 0){
    std::cout << "============================== start fitting improved iteration" << std::endl;  
  }

  int optHGCROC = 0;
  if (typeRO == ReadOut::Type::Hgcroc){
    optHGCROC = 1;
  }
  // define CalibSummary object for this run -EP
  CalibSummary tileSum = CalibSummary(calib.GetRunNumber(), calib.GetRunNumber(), calib.GetVop(), it->second.pdg, optHGCROC);
  tileSum.SetRunProperties(it->second);
  tileSum.SetRefRunNr(calib.GetRunNumber());

  for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){ // GetImprovedScaling() spectra loop
    if (currCells%20 == 0 && currCells > 0 && debug > 0)
      std::cout << "============================== cell " <<  currCells << " / " << hSpectraTrigg.size() << " cells" << std::endl;
    currCells++;
    long cellID     = ithSpectraTrigg->second.GetCellID();    
    ithSpectra      = hSpectra.find(cellID);
    if (calib.GetBadChannel(cellID) < 2){
      if ( debug > 1)std::cout << "=======> skipped cell " << cellID << " masked in BC map" << std::endl;
      continue;
    }
    // HGCROC data has unphysical bin-to-bin jumps add XX% sys on top of individual for fitting
    double relSysF  = 0.15;
    if (typeRO == ReadOut::Type::Hgcroc){
      // ithSpectra->second.GetHG()->Rebin(2);
      // ithSpectraTrigg->second.GetHG()->Rebin(2);
      for (Int_t b = 1; b < ithSpectraTrigg->second.GetHG()->GetNbinsX()+1; b++){
        double errWithSys= TMath::Sqrt(relSysF*relSysF+TMath::Power(ithSpectra->second.GetHG()->GetBinError(b)/ithSpectra->second.GetHG()->GetBinContent(b),2))*ithSpectra->second.GetHG()->GetBinContent(b);
        double errWithSysT= TMath::Sqrt(relSysF*relSysF+TMath::Power(ithSpectraTrigg->second.GetHG()->GetBinError(b)/ithSpectraTrigg->second.GetHG()->GetBinContent(b),2))*ithSpectraTrigg->second.GetHG()->GetBinContent(b);
        ithSpectra->second.GetHG()->SetBinError(b,errWithSys);        
        ithSpectraTrigg->second.GetHG()->SetBinError(b,errWithSysT);
      }
    }

    for (int p = 0; p < 6; p++){
      parameters[p]   = 0;
      parErrAndRes[p] = 0;
    }
    
    isGood=ithSpectraTrigg->second.FitMipHG(parameters, parErrAndRes, debug, yearData, true, calib.GetVov(), averageScale);
  
    tileSum.Fill(ithSpectraTrigg->second.GetCalib());
    
    // get reduced chi^2 from mip peak fit
    double redChi2 = parErrAndRes[4] / parErrAndRes[5]; // chi2/ndf

    int layer       = setup->GetLayer(cellID);
    int chInLayer   = setup->GetChannelInLayerFull(cellID, detConf);
    int row         = setup->GetRow(cellID);
    int col         = setup->GetColumn(cellID);
    int mod         = setup->GetModule(cellID);
    int bin2D       = hspectraHGMaxVsLayer->FindBin(layer,chInLayer);
  
    double pedSigHG = calib.GetPedestalSigH(cellID);
    double maxBin   = 0;
    if (typeRO == ReadOut::Type::Caen){ 
      maxBin   = 3800;
    } else {
      maxBin   = 1024;
    }

    Int_t binNLow   = ithSpectraTrigg->second.GetHG()->FindBin(-1*pedSigHG);
    Int_t binNHigh  = ithSpectraTrigg->second.GetHG()->FindBin(3*pedSigHG);
    Int_t binSHigh  = ithSpectraTrigg->second.GetHG()->FindBin(maxBin);
    
		// S ~ mip triggers, B ~ everything
    double S_NoiseR = ithSpectraTrigg->second.GetHG()->Integral(binNLow, binNHigh);
    double S_SigR   = ithSpectraTrigg->second.GetHG()->Integral(binNHigh, binSHigh);
    
    double B_NoiseR = ithSpectra->second.GetHG()->Integral(binNLow , binNHigh);
    double B_SigR   = ithSpectra->second.GetHG()->Integral(binNHigh, binSHigh);
    
    double SB_NoiseR  = (B_NoiseR != 0.) ? S_NoiseR/B_NoiseR : 0; // triggered noise / full noise (suppression of noise region from applying mip trigger) 
    double SB_SigR    = (B_SigR != 0.) ? S_SigR/B_SigR : 0; // suppression of signal region from applying mip trigger
    
    meanSB_NoiseR += SB_NoiseR;
    meanSB_SigR += SB_SigR;

    double SNR_trigg = (S_NoiseR != 0.) ? S_SigR/S_NoiseR : 0;

    hmipTriggers->SetBinContent(bin2D, ithSpectraTrigg->second.GetHG()->GetEntries());
    hSuppresionNoise->SetBinContent(bin2D, SB_NoiseR);
    hSuppresionSignal->SetBinContent(bin2D, SB_SigR);
    hSNRTriggVsLayer->SetBinContent(bin2D, SNR_trigg);
  
    // get 2D and 3D beam profiles 
    int thisbinx = setup->GetAbsColumn(cellID, detConf)+1; // the +1s are due to the 0th bin in root being underflow
    int thisbiny = setup->GetAbsRow(cellID, detConf) +1;
    int thisbinz = layer + 1;
    int numMipTrig = ithSpectraTrigg->second.GetHG()->GetEntries();
    hMipTriggXY->SetBinContent(thisbinx, thisbiny, hMipTriggXY->GetBinContent(thisbinx, thisbiny) + numMipTrig);
    hMipTriggXYZ->SetBinContent(thisbinx, thisbinz, thisbiny, numMipTrig);
  
    
    
    // estimate separation between noise and mip peaks
    //double peaksep = parameters[1]-ithSpectraTrigg->second.GetMaxXInRangeHG(-1*pedSigHG, 3*pedSigHG);

    double maxHG      = -10000.;
    double maxLG      = -10000.;
    double maxLGCalc  = -10000.;
    double maxLGCalcA = -10000.;
    if (isGood){
      hMPVvsNoisePeak->Fill(ithSpectraTrigg->second.GetMaxXInRangeHG(-1*pedSigHG, 3*pedSigHG), parameters[1]);
      //hPeakSeparation->Fill(peaksep);
      //hSNRTrigg->Fill(SNR_trigg);
      hHGscaleChi2VsLayer->SetBinContent(bin2D, redChi2);
      //hChi2VsNMipTrigg->Fill(numMipTrig, redChi2);     
      
      // get uncertainty on HG Max
      double rel_err_L_MPV = parErrAndRes[1]/parameters[1]; // Landau MPV error / MPV
      double sigma_Max = rel_err_L_MPV * parameters[4]; // relative MPV err * Max ADC value
      hspectraHGMaxVsLayer->SetBinContent(bin2D, parameters[4]);
      hspectraHGMaxVsLayer->SetBinError(bin2D, sigma_Max);
      hspectraHGFWHMVsLayer->SetBinContent(bin2D, parameters[5]);
      hspectraHGLMPVVsLayer->SetBinContent(bin2D, parameters[1]);
      hspectraHGLMPVVsLayer->SetBinError(bin2D, parErrAndRes[1]);
      hspectraHGLSigmaVsLayer->SetBinContent(bin2D, parameters[0]);
      hspectraHGLSigmaVsLayer->SetBinError(bin2D, parErrAndRes[0]);
      hspectraHGGSigmaVsLayer->SetBinContent(bin2D, parameters[3]);
      hspectraHGGSigmaVsLayer->SetBinError(bin2D, parErrAndRes[3]);
      maxHG       = parameters[4];
      maxLGCalc   = calib.GetCalcScaleLow(cellID);
      maxLGCalcA  = calib.GetCalcScaleLowAlter(cellID);
    }
    
    if (typeRO == ReadOut::Type::Caen) {
      for (int p = 0; p < 6; p++){
        parameters[p]   = 0;
        parErrAndRes[p] = 0;
      }
      isGood=ithSpectraTrigg->second.FitMipLG(parameters, parErrAndRes, debug, yearData, true, calib.GetVov(),  averageScaleL);
      if (isGood){	
        hspectraLGMaxVsLayer->SetBinContent(bin2D, parameters[4]);
        hspectraLGFWHMVsLayer->SetBinContent(bin2D, parameters[5]);
        hspectraLGLMPVVsLayer->SetBinContent(bin2D, parameters[1]);
        hspectraLGLMPVVsLayer->SetBinError(bin2D, parErrAndRes[1]);
        hspectraLGLSigmaVsLayer->SetBinContent(bin2D, parameters[0]);
        hspectraLGLSigmaVsLayer->SetBinError(bin2D, parErrAndRes[0]);
        hspectraLGGSigmaVsLayer->SetBinContent(bin2D, parameters[3]);
        hspectraLGGSigmaVsLayer->SetBinError(bin2D, parErrAndRes[3]);
        maxLG = parameters[4];
        hRatioMaxLGCalcLG->Fill(maxLGCalc/maxLG);
        hRatioMaxLGCalcAlterLG->Fill(maxLGCalcA/maxLG);
        hRatioMaxLGHG->Fill(maxLG/maxHG);
      }
    }
    
    
  } // end GetImprovedScaling() spectra loop
  if ( debug > 0)
    std::cout << "============================== done fitting improved iteration" << std::endl;

  
  meanSB_NoiseR = meanSB_NoiseR/hSpectraTrigg.size();
  meanSB_SigR   = meanSB_SigR/hSpectraTrigg.size();
  //==================================================================================
  // write calibration to file
  //==================================================================================
  RootOutput->cd();
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }
  
  TcalibOut->Fill();
  TcalibOut->Write();
  int actChA                     = 0;
  double averageScaleUpdated     = calib.GetAverageScaleHigh(actChA);
  double averageScaleUpdatedLow  = 0.;
  int actChAalt                  = 0;
  double averageNTilesA          = 0.;
  double averageScaleUpPerTile   = calib.GetAverageScaleHighPerSingleLayer(actChAalt, averageNTilesA);
  double meanFWHMHG              = calib.GetAverageScaleWidthHigh();
  double meanFWHMLG              = 0.;

  if (typeRO == ReadOut::Type::Caen) {
    averageScaleUpdatedLow  = calib.GetAverageScaleLow();
    meanFWHMLG              = calib.GetAverageScaleWidthLow();
  }
  
  if (typeRO == ReadOut::Type::Caen) {
    std::cout << "average input HG mip: " << averageScale << " LG mip: "<< averageScaleL << "\t act. ch: "<< actCh1st<< std::endl;
    std::cout << "average updated HG mip: " << averageScaleUpdated << " LG mip: "<< averageScaleUpdatedLow << "\t act. ch: "<< actChA<< std::endl;
  } else {
    std::cout << "average input mip: " << averageScale << " per tile mip: "<< averageScalePerTile << "\t act. ch: "<< actCh1st << "\t av tiles/seg "<< averageNTiles << std::endl;
    std::cout << "average updated mip: " << averageScaleUpdated << " per tile mip: "<< averageScaleUpPerTile << "\t act. ch: "<< actChA<< "\t av tiles/seg "<< averageNTilesA << std::endl;
  }
  RootOutput->Close();
  
  //==================================================================================
  // write hists to histo output file
  //==================================================================================
  RootOutputHist->cd("IndividualCellsTrigg");
    for(ithSpectra=hSpectraTrigg.begin(); ithSpectra!=hSpectraTrigg.end(); ++ithSpectra){
      ithSpectra->second.Write(true);
    }
  RootOutputHist->cd();
    
    hspectraHGMaxVsLayer->Write();
    hspectraHGFWHMVsLayer->Write();
    hspectraHGLMPVVsLayer->Write();
    hspectraHGLSigmaVsLayer->Write();
    hspectraHGGSigmaVsLayer->Write();
    hHGscaleChi2VsLayer->Write();
    //hChi2VsNMipTrigg->Write();
    hMPVvsNoisePeak->Write();
    hSNRTriggVsLayer->Write();
    //hPeakSeparation->Write();
    //hSNRTrigg->Write();
    hMipTriggXY->Write();
    hMipTriggXYZ->Write();
    if (typeRO == ReadOut::Type::Caen){
      hspectraLGMaxVsLayer->Write();
      hspectraLGFWHMVsLayer->Write();
      hspectraLGLMPVVsLayer->Write();
      hspectraLGLSigmaVsLayer->Write();
      hspectraLGGSigmaVsLayer->Write();
      hRatioMaxLGCalcLG->Write();
      hRatioMaxLGCalcAlterLG->Write();
      hRatioMaxLGHG->Write();
    }
    hmipTriggers->Write();
    hSuppresionNoise->Write();
    hSuppresionSignal->Write();
    
    tileSum.Write(RootOutputHist);
  // fill calib tree & write it
  // close open root files
  RootOutputHist->Write();
  RootOutputHist->Close();

  // close open input root file
  RootInput->Close();

  //==================================================================================
  // Set up general plotting variables
  //==================================================================================  
  // create directory for plot output
  TString outputDirPlots  = GetPlotOutputDir();
  gSystem->Exec("mkdir -p "+outputDirPlots);
  
  Double_t textSizeRel = 0.035;
  StyleSettingsBasics("pdf");
  SetPlotStyle();  
  std::map<int, CalibSummary> sumCalibs;
  sumCalibs[runNr]=tileSum;

  //==================================================================================
  // Create canvases for channel overview plotting
  //==================================================================================
  TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);
  TCanvas* canvas1DRunsOverlay = new TCanvas("canvas1DRunsOverlay","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas1DRunsOverlay, 0.075, 0.015, 0.025, 0.09);

  canvas2DCorr->SetLogz(0);
  PlotSimple2D( canvas2DCorr, hspectraHGMaxVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_MaxMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT Max_{HG} #GT = %.1f", averageScaleUpdated) );
  PlotSimple2D( canvas2DCorr, hspectraHGFWHMVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_FWHMMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT FWHM_{HG} #GT = %.1f", meanFWHMHG));
  PlotSimple2D( canvas2DCorr, hspectraHGLMPVVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_LandMPVMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGLSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_LandSigMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGGSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_GaussSigMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hSNRTriggVsLayer, -10000, -10000, textSizeRel, Form("%s/SNRTriggVsLayer.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hHGscaleChi2VsLayer, -10000, -10000, textSizeRel, Form("%s/HGscaleChi2VsLayer.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hMipTriggXY, -10000, -10000, textSizeRel, Form("%s/MipTriggXY.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  
  canvas2DCorr->SetLogz(1);
  TString drawOpt = "colz";
  if (yearData == 2023)
    drawOpt = "colz,text";
  PlotSimple2D( canvas2DCorr, hmipTriggers, -10000, -10000, textSizeRel, Form("%s/MuonTriggers.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, drawOpt, true, Form( "evt. collected = %d", evts));
  PlotSimple2D( canvas2DCorr, hSuppresionNoise, -10000, -10000, textSizeRel, Form("%s/SuppressionNoise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, drawOpt, true, Form( "#LT S/B noise #GT = %.3f", meanSB_NoiseR));
  PlotSimple2D( canvas2DCorr, hSuppresionSignal, -10000, -10000, textSizeRel, Form("%s/SuppressionSignal.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, drawOpt, true, Form( "#LT S/B signal #GT = %.3f", meanSB_SigR));

  PlotCalibRunOverlay( canvas1DRunsOverlay, 0, sumCalibs, textSizeRel, 
                      Form("%s/HGPedSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);
  PlotCalibRunOverlay( canvas1DRunsOverlay, 1, sumCalibs, textSizeRel, 
                      Form("%s/HGPedWidthSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);
  PlotCalibRunOverlay( canvas1DRunsOverlay, 2, sumCalibs, textSizeRel, 
                      Form("%s/LGPedSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);
  PlotCalibRunOverlay( canvas1DRunsOverlay, 3, sumCalibs, textSizeRel, 
                      Form("%s/LGPedWidthSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);
  PlotCalibRunOverlay( canvas1DRunsOverlay, 4, sumCalibs, textSizeRel, 
                    Form("%s/HGScaleSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);
  PlotCalibRunOverlay( canvas1DRunsOverlay, 5, sumCalibs, textSizeRel, 
                    Form("%s/HGScaleWidthSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);

  
  
  if (typeRO == ReadOut::Type::Caen){
    canvas2DCorr->SetLogz(0);
    PlotSimple2D( canvas2DCorr, hspectraLGMaxVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_MaxMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT Max_{LG} #GT = %.1f", averageScaleUpdatedLow));
    PlotSimple2D( canvas2DCorr, hspectraLGFWHMVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_FWHMMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "#LT FWHM_{LG} #GT = %.1f", meanFWHMLG));
    PlotSimple2D( canvas2DCorr, hspectraLGLMPVVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_LandMPVMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGLSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_LandSigMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGGSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_GaussSigMip.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    
    PlotSimple1D(canvas1DRunsOverlay, hRatioMaxLGCalcLG, -10000, -10000, textSizeRel, 
              Form("%s/RatioMaxLGCalcLG.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("%d/%d cells, #mu = %.2f", (Int_t)hRatioMaxLGCalcLG->GetEntries(), setup->GetNActiveCells(), hRatioMaxLGCalcLG->GetMean() ));
    PlotSimple1D(canvas1DRunsOverlay, hRatioMaxLGCalcAlterLG, -10000, -10000, textSizeRel, 
              Form("%s/RatioMaxLGCalcAlterLG.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("%d/%d cells, #mu = %.2f", (Int_t)hRatioMaxLGCalcAlterLG->GetEntries(), setup->GetNActiveCells(), hRatioMaxLGCalcAlterLG->GetMean() ));
    PlotSimple1D(canvas1DRunsOverlay, hRatioMaxLGHG, -10000, -10000, textSizeRel, 
              Form("%s/RatioMaxLGHG.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("%d/%d cells, #mu = %.2f", (Int_t)hRatioMaxLGHG->GetEntries(), setup->GetNActiveCells(), hRatioMaxLGHG->GetMean() ));

    PlotCalibRunOverlay( canvas1DRunsOverlay, 6, sumCalibs, textSizeRel, 
                        Form("%s/LGScaleSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second, "", debug);
    PlotCalibRunOverlay( canvas1DRunsOverlay, 7, sumCalibs, textSizeRel, 
                        Form("%s/LGScaleWidthSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second, "", debug);

    PlotCalibRunOverlay( canvas1DRunsOverlay, 8, sumCalibs, textSizeRel, 
                        Form("%s/LGHGCorr.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second, "", debug);
    PlotCalibRunOverlay( canvas1DRunsOverlay, 9, sumCalibs, textSizeRel, 
                        Form("%s/HGLGCorr.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second, "", debug);
    PlotCalibRunOverlay( canvas1DRunsOverlay, 10, sumCalibs, textSizeRel, 
                        Form("%s/LGScaleCalcSummary.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second,"", debug);  
    PlotCalibRunOverlay( canvas1DRunsOverlay, 11, sumCalibs, textSizeRel, 
                        Form("%s/LGHGOffsetCorr.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second, "", debug);
    PlotCalibRunOverlay( canvas1DRunsOverlay, 12, sumCalibs, textSizeRel, 
                        Form("%s/HGLGOffsetCorr.%s",outputDirPlots.Data(),plotSuffix.Data()), it->second, "", debug);

  }

  Double_t maxHG          = ReturnMipPlotRangeDepVov(calib.GetVov(),true, typeRO)*nSampleHGCROCInt;
  Double_t minHG          = ReturnMipMinPlotRangeDepVov(calib.GetVov(),true, typeRO);
  Double_t maxLG          = ReturnMipPlotRangeDepVov(calib.GetVov(),false, typeRO);
  Double_t maxTriggPPlot  = maxHG*2;
  Int_t textSizePixel     = 30;
  if (typeRO != ReadOut::Type::Caen)
    maxTriggPPlot = 150;

  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // Single layer plotting
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  MultiCanvas panelPlot(detConf, "ImpScale");
  bool init1D = panelPlot.Initialize(1);
    
  std::cout << "plotting single layers" << std::endl;
  panelPlot.PlotMipWithFits( hSpectra, hSpectraTrigg, 1, minHG, maxHG, 1.2, 
                              Form("%s/MIP_HG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
  panelPlot.PlotTriggerPrim( hSpectraTrigg, averageScalePerTile, factorMinTrigg, factorMaxTrigg, 0, maxTriggPPlot, 1.2,
                            Form("%s/TriggPrimitive" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
  if (typeRO == ReadOut::Type::Caen){
    panelPlot.PlotMipWithFits( hSpectra, hSpectraTrigg, 0, -20, maxLG, 1.2, 
                              Form("%s/MIP_LG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer );
  }
  std::cout << "done plotting" << std::endl;

  //==================================================================================
  // Single tile plotting
  //==================================================================================
  if (ExtPlot > 2){
    TString outputDirPlotsSingle = Form("%s/SingleTiles",outputDirPlots.Data());
    gSystem->Exec("mkdir -p "+outputDirPlotsSingle);

    
    TCanvas* canvasSTile = new TCanvas("canvasSingleTile","",0,0,1600,1300);  // gives the page size
    DefaultCanvasSettings( canvasSTile, 0.08, 0.01, 0.01, 0.082);

    int counter = 0;
    for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){
      counter++;
      long cellID     = ithSpectraTrigg->second.GetCellID();
      int row = setup->GetRow(cellID);
      int col = setup->GetColumn(cellID);
      int lay = setup->GetLayer(cellID);
      int mod = setup->GetModule(cellID);

      PlotMipWithFitsSingleTile (canvasSTile, 0.95,  0.95, Double_t(textSizePixel)*2/1600., textSizePixel*2, 
                                hSpectra, hSpectraTrigg, true,  -100, maxHG, 1.2, cellID,  Form("%s/MIP_HG_Tile_M%02d_L%02d_R%02d_C%02d.%s" ,outputDirPlotsSingle.Data(), mod, lay, row, col, plotSuffix.Data()), it->second);
    }
  }
  return true;
} // end GetImprovedScaling()

//***********************************************************************************************
//*********************** strip noise from sample and fit ***************************************
//***********************************************************************************************
bool Analyses::GetNoiseSampleAndRefitPedestal(void){
  std::cout<<"GetNoiseSampleAndRefitPedestal"<<std::endl;
  // find detector config
  DetConf::Type detConf = setup->GetDetectorConfig();

  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);
  
  std::map<int,TileSpectra> hSpectra;
  std::map<int,TileSpectra> hSpectraTrigg;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int, TileSpectra>::iterator ithSpectraTrigg;
  
  // create output file for histos
  if (!CreateOutputRootHistFile()) return false;

  // setup trigger sel
  double factorMinTrigg   = 0.5;
  if(yearData == 2023)
    factorMinTrigg        = 0.1;
  // create HG and LG histo's per channel
  TH2D* hspectraHGvsCellID      = new TH2D( "hNoiseTriggeredSpectraHG_vsCellID","Noise trigg ADC spectrum High Gain vs CellID; cell ID; ADC_{HG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,0,4000);
  hspectraHGvsCellID->SetDirectory(0);
  TH2D* hspectraLGvsCellID      = new TH2D( "hNoiseTriggeredSpectraLG_vsCellID","Noise trigg ADC spectrum Low Gain vs CellID; cell ID; ADC_{LG} (arb. units)  ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,0,4000);
  hspectraLGvsCellID->SetDirectory(0);
  
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->mkdir("IndividualCellsTrigg");
  RootOutputHist->cd("IndividualCellsTrigg");  
  
  //***********************************************************************************************
  //************************* first pass over tree to extract spectra *****************************
  //***********************************************************************************************  
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  int evts=TdataIn->GetEntries();
  int runNr = -1;
  int actCh = 0;
  double averageScale     = calib.GetAverageScaleHigh(actCh);
  double averageScaleLow  = calib.GetAverageScaleLow();
  std::cout << "average HG mip: " << averageScale << " LG mip: "<< averageScaleLow << std::endl;
  for(int i=0; i<evts; i++){
    TdataIn->GetEntry(i);
    if (i == 0)runNr = event.GetRunNumber();
    TdataIn->GetEntry(i);
    if (i%5000 == 0 && i > 0 && debug > 0) std::cout << "Reading " <<  i << " / " << evts << " events" << std::endl;
    for(int j=0; j<event.GetNTiles(); j++){
      Caen* aTile=(Caen*)event.GetTile(j);
      if (i == 0 && debug > 2) std::cout << ((TString)setup->DecodeCellID(aTile->GetCellID())).Data() << std::endl;
      long currCellID = aTile->GetCellID();
      
      // read current tile
      ithSpectraTrigg=hSpectraTrigg.find(aTile->GetCellID());
      // estimate local muon trigger
      bool localNoiseTrigg = event.InspectIfNoiseTrigg(currCellID, averageScale, factorMinTrigg);
      
      if(ithSpectraTrigg!=hSpectraTrigg.end()){
        ithSpectraTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
      } else {
        RootOutputHist->cd("IndividualCellsTrigg");
        hSpectraTrigg[currCellID]=TileSpectra("mipTrigg",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt, debug);
        hSpectraTrigg[currCellID].FillTrigger(aTile->GetLocalTriggerPrimitive());;
        RootOutput->cd();
      }
      
      ithSpectra=hSpectra.find(aTile->GetCellID());
      if (ithSpectra!=hSpectra.end()){
        ithSpectra->second.FillSpectraCAEN(aTile->GetADCLow(),aTile->GetADCHigh());
      } else {
        RootOutputHist->cd("IndividualCells");
        hSpectra[currCellID]=TileSpectra("mip1st",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt, debug);
        hSpectra[aTile->GetCellID()].FillSpectraCAEN(aTile->GetADCLow(),aTile->GetADCHigh());;

        RootOutput->cd();
      }
    
      // only fill tile spectra if X surrounding tiles on average are compatible with pure noise
      if (localNoiseTrigg){
        aTile->SetLocalTriggerBit(2);
        ithSpectraTrigg=hSpectraTrigg.find(aTile->GetCellID());
        ithSpectraTrigg->second.FillSpectraCAEN(aTile->GetADCLow(),aTile->GetADCHigh());
        
        hspectraHGvsCellID->Fill(aTile->GetCellID(), aTile->GetADCHigh());
        hspectraLGvsCellID->Fill(aTile->GetCellID(), aTile->GetADCLow());
      }
    }
    RootOutput->cd();
    TdataOut->Fill();
  }
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  //***********************************************************************************************
  //***** Monitoring histos for fits results of 2nd iteration ******************
  //***********************************************************************************************
  RootOutputHist->cd();
  int maxChannelPerLayer             = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod    = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);

  // monitoring trigger 
  TH2D* hnoiseTriggers              = new TH2D( "hnoiseTriggers","muon triggers; layer; brd channel; counts ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hnoiseTriggers->SetDirectory(0);
  TH1D* hMeanPedHGvsCellID      = new TH1D( "hMeanPedHG_vsCellID","mean Ped High Gain vs CellID ; cell ID; #mu_{noise, HG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMeanPedHGvsCellID->SetDirectory(0);
  TH2D* hspectraHGMeanVsLayer   = new TH2D( "hspectraHGMeanVsLayer","Mean Ped High Gain vs CellID; layer; brd channel; #mu_{Ped HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGMeanVsLayer->SetDirectory(0);
  TH2D* hspectraHGSigmaVsLayer  = new TH2D( "hspectraHGSigmaVsLayer","Mean Ped High Gain vs CellID; layer; brd channel; #sigma_{Ped HG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraHGSigmaVsLayer->SetDirectory(0);
  TH1D* hMeanPedLGvsCellID      = new TH1D( "hMeanPedLG_vsCellID","mean Ped Low Gain vs CellID ; cell ID; #mu_{noise, LG} (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMeanPedLGvsCellID->SetDirectory(0);
  TH2D* hspectraLGMeanVsLayer   = new TH2D( "hspectraLGMeanVsLayer","Mean Ped Low Gain vs CellID; layer; brd channel; #mu_{PED LG} (arb. units) ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGMeanVsLayer->SetDirectory(0);
  TH2D* hspectraLGSigmaVsLayer  = new TH2D( "hspectraLGSigmaVsLayer","Mean Ped Low Gain vs CellID; layer; brd channel; #sigma_{Ped LG} (arb. units)",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hspectraLGSigmaVsLayer->SetDirectory(0);

  if ( debug > 0)
    std::cout << "============================== starting fitting" << std::endl;

  int currCells = 0;
  double* parameters    = new double[6];
  for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){
    for (int p = 0; p < 6; p++){
      parameters[p]   = 0;
    }

    if (currCells%20 == 0 && currCells > 0 && debug > 0)
      std::cout << "============================== cell " <<  currCells << " / " << hSpectraTrigg.size() << " cells" << std::endl;
    currCells++;
    if ( debug > 2) std::cout << ((TString)setup->DecodeCellID(ithSpectraTrigg->second.GetCellID())).Data() << std::endl;
    ithSpectraTrigg->second.FitNoise(parameters, yearData, true);
    hMeanPedHGvsCellID->SetBinContent(hMeanPedHGvsCellID->FindBin(ithSpectraTrigg->second.GetCellID()), parameters[4]);
    hMeanPedHGvsCellID->SetBinError  (hMeanPedHGvsCellID->FindBin(ithSpectraTrigg->second.GetCellID()), parameters[6]);
    hMeanPedLGvsCellID->SetBinContent(hMeanPedLGvsCellID->FindBin(ithSpectraTrigg->second.GetCellID()), parameters[0]);
    hMeanPedLGvsCellID->SetBinError  (hMeanPedLGvsCellID->FindBin(ithSpectraTrigg->second.GetCellID()), parameters[2]);
    
    int layer           = setup->GetLayer(ithSpectraTrigg->second.GetCellID());
    int chInLayer       = setup->GetChannelInLayerFull(ithSpectraTrigg->second.GetCellID(),detConf);
    hspectraHGMeanVsLayer->SetBinContent(hspectraHGMeanVsLayer->FindBin(layer,chInLayer), parameters[4]);
    hspectraHGMeanVsLayer->SetBinError(hspectraHGMeanVsLayer->FindBin(layer,chInLayer), parameters[5]);
    hspectraHGSigmaVsLayer->SetBinContent(hspectraHGSigmaVsLayer->FindBin(layer,chInLayer), parameters[6]);
    hspectraHGSigmaVsLayer->SetBinError(hspectraHGSigmaVsLayer->FindBin(layer,chInLayer), parameters[7]);
    hspectraLGMeanVsLayer->SetBinContent(hspectraLGMeanVsLayer->FindBin(layer,chInLayer), parameters[0]);
    hspectraLGMeanVsLayer->SetBinError(hspectraLGMeanVsLayer->FindBin(layer,chInLayer), parameters[1]);
    hspectraLGSigmaVsLayer->SetBinContent(hspectraLGSigmaVsLayer->FindBin(layer,chInLayer), parameters[2]);
    hspectraLGSigmaVsLayer->SetBinError(hspectraLGSigmaVsLayer->FindBin(layer,chInLayer), parameters[3]);
    
    hnoiseTriggers->SetBinContent(hnoiseTriggers->FindBin(layer,chInLayer), ithSpectraTrigg->second.GetHG()->GetEntries());
  }
  if ( debug > 0)
    std::cout << "============================== done fitting" << std::endl;
  
  RootOutput->cd();
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }


  TcalibOut->Fill();
  TcalibOut->Write();
  
  RootOutput->Write();
  RootOutput->Close();


  RootOutputHist->cd("IndividualCellsTrigg");
    for(ithSpectra=hSpectraTrigg.begin(); ithSpectra!=hSpectraTrigg.end(); ++ithSpectra){
      ithSpectra->second.Write(true);
    }
  RootOutputHist->cd();
    
    hMeanPedHGvsCellID->Write();
    hMeanPedLGvsCellID->Write();
    hspectraHGMeanVsLayer->Write();
    hspectraHGSigmaVsLayer->Write();
    hspectraLGMeanVsLayer->Write(); 
    hspectraLGSigmaVsLayer->Write();
    hspectraHGvsCellID->Write();
    hspectraLGvsCellID->Write();
        
    hnoiseTriggers->Write();
  // close open root files
  RootOutputHist->Write();
  RootOutputHist->Close();

  RootInput->Close();

  // Get run info object
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  
  // create directory for plot output
  TString outputDirPlots = GetPlotOutputDir();
  gSystem->Exec("mkdir -p "+outputDirPlots);
  
  //**********************************************************************
  // Create canvases for channel overview plotting
  //**********************************************************************
  Double_t textSizeRel = 0.035;
  StyleSettingsBasics("pdf");
  SetPlotStyle();

  TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);

  canvas2DCorr->SetLogz(0);
  PlotSimple2D( canvas2DCorr, hspectraHGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true );
  PlotSimple2D( canvas2DCorr, hspectraHGSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/HG_NoiseSigma.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraLGMeanVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_NoiseMean.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraLGSigmaVsLayer, -10000, -10000, textSizeRel, Form("%s/LG_NoiseSigma.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  canvas2DCorr->SetLogz(1);
  PlotSimple2D( canvas2DCorr, hspectraHGvsCellID, -10000, -10000, textSizeRel, Form("%s/HG_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraLGvsCellID, -10000, -10000, textSizeRel, Form("%s/LG_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  
  PlotSimple2D( canvas2DCorr, hnoiseTriggers, -10000, -10000, textSizeRel, Form("%s/LG_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, Form( "evt. coll = %d", evts));
  
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // Multipanel plotting
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  MultiCanvas panelPlot(detConf, "NoiseSample");
  bool init1D = panelPlot.Initialize(1);
    
  panelPlot.PlotNoiseAdvWithFits(hSpectra, hSpectraTrigg, 1, 0, 450, 1.2, 
                                  Form("%s/NoiseTrigg_HG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib);
  

  
  return true;
}

//***********************************************************************************************
//*********************** Evaluate local triggers only and store information ********************
//***********************************************************************************************
bool Analyses::RunEvalLocalTriggers(void){
  std::cout<<"EvalLocalTriggers"<<std::endl;

  // find detector config
  DetConf::Type detConf   = setup->GetDetectorConfig();
  
  // read full run list
  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);

  RootOutput->cd();
  // reading calib object
  std::cout << "starting to run trigger eval: " << TcalibIn <<  "\t" << TcalibIn->GetEntry(0) << std::endl;
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  // reading first event in tree to extract runnumber & RO-type
  TdataIn->GetEntry(0);
  int evts              = TdataIn->GetEntries();
  Int_t runNr           = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  // reset calib object event infos
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumber(runNr);
  calib.SetBeginRunTime(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  
  // getting averages from calib objects
  int actCh1st = 0;
  double averageScale = calib.GetAverageScaleHigh(actCh1st);
  int actChalt                  = 0;
  double averageNTiles          = 0.;
  double averageScalePerTile    = calib.GetAverageScaleHighPerSingleLayer(actChalt, averageNTiles);
  double avLGHGCorr             = calib.GetAverageLGHGCorr();
  double avLGHGCorrOff          = calib.GetAverageLGHGCorrOff();
  std::cout << "average HG mip: " << averageScale << "\t per tile: " <<  averageScalePerTile << "\t active ch: "<< actCh1st << "\t av NTiles/seg: " << averageNTiles << std::endl;

  int actCh1stL               = 0;
  double averageScaleL        = 0;
  int actChaltL               = 0;
  double averageNTilesL       = 0.;
  double averageScaleLPerTile = 0;
  if (typeRO == ReadOut::Type::Caen ){
    averageScaleL = calib.GetAverageScaleLow(actCh1stL);
    averageScaleLPerTile     = calib.GetAverageScaleLowPerSingleLayer(actChaltL, averageNTilesL);
    std::cout << "average LG mip: " << averageScaleL << "\t per tile: " <<  averageScaleLPerTile << "\t active ch: "<< actCh1stL << "\t av NTiles/seg: " << averageNTilesL << std::endl;
  }
  
  // Set correct calib scale for trigger eval
  double calibScale           = 0;
  if (typeRO == ReadOut::Type::Caen ){
    // LG scale as evaluated from fits
    if (calibOption == 0){
      calibScale  = averageScaleLPerTile;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all LG evaluated fits, averages is: " << calibScale << std::endl;
    // LG scale calc from HG
    } else if (calibOption == 1){
      calibScale  = (averageScalePerTile-avLGHGCorrOff)/avLGHGCorr;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all HG evaluated fits and calculates LG equivalent, averages is: " << calibScale << std::endl;
    // HG scale as evaluated from fits
    } else if (calibOption >= 2){
      calibScale  = averageScalePerTile;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all HG evaluated fits, averages is: " << calibScale << std::endl;
    } else {
      std::cout << "This calib option is unknown: " << calibOption << " *************** ABORTING!!!!" << std::endl;
      return false;
    }
  } else {
    calibScale  = averageScalePerTile;
    std::cout << " Calibrating using average ADC max fits, averages is: " << calibScale << std::endl;
  }
  //==================================================================================
  // setup waveform builder for HGCROC data
  //==================================================================================
  waveform_fit_base *waveform_builder = nullptr;
  if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101){
    waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
  } else {
    waveform_builder = new max_sample_fit();
  }
  
  // setup local trigger sel
  TRandom3* rand    = new TRandom3();
  Int_t localTriggerTiles     = 4;
  if (yearData == 2023){
    localTriggerTiles         = 6;
  }
  double factorMinTrigg       = 0.8;
  double factorMinTriggNoise  = 0.2;
  double factorMaxTrigg       = 2.5;
  if (yearData == 2023){
    factorMinTrigg            = 0.9;
    factorMaxTrigg            = 2.;
  }
  
  // reset maximum number of events if requested
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  
  // set cout frequent
  int outCount                = 1000;
  if (evts < 10000)
    outCount  = 500;
  if (evts > 100000)
    outCount  = 5000;
  
  //==================================================================================
  // Create & setup general monitoring histograms
  //==================================================================================  
  // create output file for histos
  if (!CreateOutputRootHistFile()) return false;
  // 2D beam profile -EP
  int maxChannelPerLayer          = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int maxChannelPerLayerSingleMod = (setup->GetNMaxColumn()+1)*(setup->GetNMaxRow()+1);
  int thisbinxmax = setup->GetNMaxColumn()+1;	
  int thisbinymax = (int)(setup->GetNMaxRow()+1)*(setup->GetNMaxModule()+1);
  int thisbinzmax = (int)setup->GetNMaxLayer()+1;
  
  RootOutputHist->cd();
  // 2D beam profile front view
  TH2D* hMipTriggXY               = new TH2D( "hMipTriggXY", "MIP Triggers summed over layers; X (col); Y (row); Num triggers", 
                                              thisbinxmax, -0.5, thisbinxmax-0.5, thisbinymax, -0.5, thisbinymax-0.5); 
  hMipTriggXY->SetDirectory(0);
  // 3D beam profile -EP
  TH3D *hMipTriggXYZ              = new TH3D( "hMipTriggXYZ", "MIP Triggers; X (col); Z (layer); Y (row); Num triggers", 
                                              thisbinxmax, -0.5, thisbinxmax-0.5, thisbinzmax, -0.5, thisbinzmax-0.5, thisbinymax, -0.5, thisbinymax-0.5);
  hMipTriggXYZ->SetDirectory(0);
  // monitoring trigger 
  TH2D* hmipTriggers              = new TH2D( "hmipTriggers","muon triggers; layer; brd channel; counts ",
                                            setup->GetNMaxLayer()+1, -0.5, setup->GetNMaxLayer()+1-0.5, maxChannelPerLayer, -0.5, maxChannelPerLayer-0.5);
  hmipTriggers->SetDirectory(0);
  // monitoring triggers vs Cell ID
  TH1D* hMipTriggersGvsCellID     = new TH1D( "hMipTriggersGvsCellID","mip Triggers vs CellID ; cell ID; Nr. mip trigg ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
  hMipTriggersGvsCellID->SetDirectory(0);

  // create tileSpectra objects
  std::map<int,TileSpectra> hSpectra;
  std::map<int,TileSpectra> hSpectraTrigg;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int, TileSpectra>::iterator ithSpectraTrigg;
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->mkdir("IndividualCellsTrigg");
  RootOutputHist->cd("IndividualCellsTrigg");  

  //==================================================================================
  // Process input tree & evaulate new triggers
  //==================================================================================  
  for(int i=0; i<evts && i < maxEvents; i++){
    TdataIn->GetEntry(i);
    if (i%outCount == 0 && debug > 0) std::cout << "Reading " <<  i << " / " << evts << " events" << std::endl;
    
    //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // Single tile processing
    //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    for(int j=0; j<event.GetNTiles(); j++){

      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // CAEN treatment
      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++      
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);      
        int currCellID = aTile->GetCellID();  
        // calculate trigger primitives
        if (EvalTriggerPrimitives) aTile->SetLocalTriggerPrimitive(event.CalculateLocalMuonTrigg(calib, rand, currCellID, localTriggerTiles, avLGHGCorr, calibOption));
        
        bool localMuonTrigg   = event.InspectIfLocalMuonTrigg(currCellID, calibScale, factorMinTrigg, factorMaxTrigg);
        bool localNoiseTrigg  = event.InspectIfNoiseTrigg(currCellID, calibScale, factorMinTriggNoise);
        aTile->SetLocalTriggerBit(0);
        if (localMuonTrigg) aTile->SetLocalTriggerBit(1);
        if (localNoiseTrigg) aTile->SetLocalTriggerBit(2);
        
      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // HGCROC treatment
      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      } else if (typeRO == ReadOut::Type::Hgcroc) {
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        int currCellID = aTile->GetCellID();  
        
        //-------------------------------------------------------------------------------
        // possibly reevaluate waveform
        //-------------------------------------------------------------------------------
        if (GetHGCROCOptInteg() > 99){
          // pedestals
          double ped    = calib.GetPedestalMeanL(currCellID);
          double pedErr = calib.GetPedestalSigL(currCellID);
          if (ped == -1000){
            ped     = calib.GetPedestalMeanH(currCellID);
            pedErr  = calib.GetPedestalSigH(currCellID);
            if (ped == -1000){
              ped     = aTile->GetPedestal();
              pedErr  = 5;
            }
          }
          // reevaluate waveform
          waveform_builder->set_waveform(aTile->GetADCWaveform());
          waveform_builder->fit_with_average_ped(ped);
          aTile->SetIntegratedADC(waveform_builder->get_E());
          aTile->SetPedestal(waveform_builder->get_pedestal());
        }
      
        // calculate trigger primitives
        aTile->SetLocalTriggerPrimitive(event.CalculateLocalMuonTrigg(calib, rand, currCellID, localTriggerTiles, 0.,0));
        
        bool localMuonTrigg   = event.InspectIfLocalMuonTrigg(currCellID, calibScale, factorMinTrigg, factorMaxTrigg);
        // if (localMuonTrigg) std::cout << " triggered " << std::endl;
        bool localNoiseTrigg  = event.InspectIfNoiseTrigg(currCellID, calibScale, factorMinTriggNoise);
        
        // reset Local trigger bit
        aTile->SetLocalTriggerBit(0);
        // set trigger bit to muon
        if (localMuonTrigg){
          aTile->SetLocalTriggerBit(1);
          hMipTriggersGvsCellID->Fill(currCellID);
          
          int layer       = setup->GetLayer(currCellID);
          int chInLayer   = setup->GetChannelInLayerFull(currCellID,detConf);
          int row         = setup->GetRow(currCellID);
          int col         = setup->GetColumn(currCellID);
          int mod         = setup->GetModule(currCellID);
          
          hmipTriggers->Fill(layer,chInLayer);
          hMipTriggXY->Fill(col, (mod*2) + row);
          hMipTriggXYZ->Fill(col, layer, (mod*2) + row);
        }
        // set trigger bit to noise
        if (localNoiseTrigg) {
          aTile->SetLocalTriggerBit(2);
        }
          
        double adc = aTile->GetIntegratedADC();
        double tot = aTile->GetRawTOT();
        double toa = aTile->GetRawTOA();

        //-------------------------------------------------------------------------------
        // filling single tile spectra for monitoring
        //-------------------------------------------------------------------------------
        ithSpectraTrigg = hSpectraTrigg.find(currCellID);
        ithSpectra      = hSpectra.find(currCellID);
        
        // create tile sprectra object if not yet there for triggered cells & fill trigger primitives
        if(ithSpectraTrigg!=hSpectraTrigg.end()){
          ithSpectraTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
        } else {
          RootOutputHist->cd("IndividualCellsTrigg");
          hSpectraTrigg[currCellID]=TileSpectra("mipTrigg",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectraTrigg[currCellID].FillTrigger(aTile->GetLocalTriggerPrimitive());;
          RootOutput->cd();
        }
        // only fill tile spectra if 4 surrounding tiles on average are compatible with muon response
        if (localMuonTrigg){
          ithSpectraTrigg=hSpectraTrigg.find(currCellID);
          ithSpectraTrigg->second.FillHGCROC(adc, toa, tot);
        }
        
        // create tile sprectra object if not yet there for all cells & fill 
        if (ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillHGCROC(adc, toa, tot);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[currCellID]=TileSpectra("mip1st",currCellID,calib.GetTileCalib(currCellID),event.GetROtype(), nSampleHGCROCInt,  debug);
          hSpectra[currCellID].FillHGCROC(adc, toa, tot);
          RootOutput->cd();
        }
      }
    }
    RootOutput->cd();
    TdataOut->Fill();
  }
  
  //==================================================================================
  // Write tree output file
  //==================================================================================
  RootOutput->cd();
    TdataOut->Write();
    TsetupIn->CloneTree()->Write();
    
    if (IsCalibSaveToFile()){
      TString fileCalibPrint = RootOutputName;
      fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
      calib.PrintCalibToFile(fileCalibPrint);
    }
    
    TcalibOut->Fill();
    TcalibOut->Write();
  RootOutput->Close();
  RootInput->Close();      
  
  //==================================================================================
  // Set up general plotting variables
  //==================================================================================
  // Get run info object
  std::map<int,RunInfo>::iterator it=ri.find(runNr);
  // create directory for plot output
  TString outputDirPlots  = GetPlotOutputDir();
  gSystem->Exec("mkdir -p "+outputDirPlots);
  
  Double_t textSizeRel = 0.035;
  StyleSettingsBasics("pdf");
  SetPlotStyle();  

  Double_t maxHG          = ReturnMipPlotRangeDepVov(calib.GetVov(),true, typeRO);
  Double_t minHG          = ReturnMipMinPlotRangeDepVov(calib.GetVov(),true, typeRO);
  Double_t maxLG          = ReturnMipPlotRangeDepVov(calib.GetVov(),false, typeRO);
  Double_t maxTriggPPlot  = maxHG*2;
  Int_t textSizePixel     = 30;
  if (typeRO != ReadOut::Type::Caen)
    maxTriggPPlot = 150;

  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // Single layer plotting
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  MultiCanvas panelPlot(detConf, "Skim");
  bool init1D = panelPlot.Initialize(1);
    
  std::cout << "plotting single layers" << std::endl;
  panelPlot.PlotMipWithFits( hSpectra, hSpectraTrigg, 1, minHG, maxHG, 1.2, 
                              Form("%s/MIP_HG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
  panelPlot.PlotTriggerPrim( hSpectraTrigg, averageScalePerTile, factorMinTrigg, factorMaxTrigg, 0, maxTriggPPlot, 1.2,
                            Form("%s/TriggPrimitive" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
  std::cout << "done plotting" << std::endl;

  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  // Overview plots
  //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
  TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);
  TCanvas* canvas1DSimple = new TCanvas("canvas1DSimple","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas1DSimple, 0.08, 0.03, 0.03, 0.07);
  
  std::cout << "plotting overview" << std::endl;
  PlotSimple2D( canvas2DCorr, hmipTriggers, -10000, -10000, textSizeRel, 
                Form("%s/MipTrigger.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hMipTriggXY, -10000, -10000, textSizeRel, 
                Form("%s/MipTriggerXY.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple1D(canvas1DSimple, hMipTriggersGvsCellID, -10000, -10000, textSizeRel, 
              Form("%s/MuonTriggVsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
  TH1D* hMipTriggersGvsCellIDPerEvt = (TH1D*)hMipTriggersGvsCellID->Clone("hMipTriggersGvsCellIDPerEvt");
  hMipTriggersGvsCellIDPerEvt->Scale(1./evts);
  hMipTriggersGvsCellIDPerEvt->GetYaxis()->SetTitle("#mu triggers/event");
  PlotSimple1D(canvas1DSimple, hMipTriggersGvsCellIDPerEvt, -10000, -10000, textSizeRel, 
              Form("%s/MuonTriggPerEventVsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);

  //==================================================================================
  // Write output hist file
  //==================================================================================
  RootOutputHist->cd();
    hMipTriggersGvsCellID->Write();
    hMipTriggersGvsCellIDPerEvt->Write();
    hmipTriggers->Write();
    hMipTriggXY->Write();
    hMipTriggXYZ->Write();
    
  RootOutputHist->cd("IndividualCellsTrigg");
    for(ithSpectraTrigg=hSpectraTrigg.begin(); ithSpectraTrigg!=hSpectraTrigg.end(); ++ithSpectraTrigg){
      ithSpectraTrigg->second.Write(true);
    }
  RootOutputHist->cd("IndividualCells");
    for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
      ithSpectra->second.Write(true);
    }
  RootOutputHist->Write();
  RootOutputHist->Close();
  
  return true;

}

//***********************************************************************************************
//*********************** Calibration routine ***************************************************
//***********************************************************************************************
bool Analyses::Calibrate(void){
  std::cout<<"Calibrate"<<std::endl;

  std::map<int,RunInfo> ri=readRunInfosFromFile(RunListInputName.Data(),debug,0);

  // Find detector config
  DetConf::Type detConf = setup->GetDetectorConfig();
  
  //=============================================================================================
  // Reset calibs if necessary
  //=============================================================================================
  std::cout << "starting to run calibration: " << TcalibIn <<  "\t" << TcalibIn->GetEntry(0) << std::endl;
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  // set external bad channel map
  if (CalcBadChannel == 1){
    calib.ReadExternalBadChannelMap(ExternalBadChannelMap, debug);
  }
  // add ToA offsets for half asics to calib objects if available
  if (ExternalToACalibOffSetFile.CompareTo("") != 0 ){
    calib.ReadExternalToAOffsets(ExternalToACalibOffSetFile,debug);
  }

  // reading first event in tree to extract runnumber & RO-type
  TdataIn->GetEntry(0);
  Int_t runNr           = event.GetRunNumber();
  ReadOut::Type typeRO  = event.GetROtype();
  std::cout<< "original run numbers calib: "<<calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  calib.SetRunNumber(runNr);
  calib.SetBeginRunTime(event.GetBeginRunTimeAlt());
  std::cout<< "reset run numbers calib: "<< calib.GetRunNumber() << "\t" << calib.GetRunNumberPed() << "\t" << calib.GetRunNumberMip() << std::endl;
  
  // Get run info object
  std::map<int,RunInfo>::iterator it=ri.find(runNr);

  //=============================================================================================
  // Create output histos
  //=============================================================================================
  if (!CreateOutputRootHistFile()) return false;
  
  TH2D* hspectraHGvsCellID          = nullptr;      // all cells raw ADC (HG - CAEN, ADC HGCROC) spectrum vs Cell ID
  TH2D* hspectraHGCorrvsCellID      = nullptr;      // all cells pedestal corrected ADC (HG - CAEN, ADC HGCROC) spectrum vs Cell ID
  TH2D* hspectraHGCorrvsCellIDNoise = nullptr;      // noise trigger flagged pedestal  ADC (HG - CAEN, ADC HGCROC) spectrum vs Cell ID
  TH1D* hSaturatedADCvsCellID       = nullptr;      // saturated HG ADC (CAEN)/ ADC (HGCROC) frequency vs cellID
  TH1D* hSaturatedADC               = nullptr;      // saturated HG ADC (CAEN)/ ADC (HGCROC) frequency per event
  
  // CAEN only
  TH2D* hspectraLGvsCellID          = nullptr;      // all cells raw LG ADC (CAEN) spectrum vs Cell ID
  TH2D* hspectraLGCorrvsCellID      = nullptr;      // all cells pedestal correctected LG ADC (CAEN) spectrum vs Cell ID
  TH2D* hspectraLGCorrvsCellIDNoise = nullptr;      // noise trigger flagged pedestal correctected LG ADC (CAEN) spectrum vs Cell ID
  TH1D* hSaturatedLGvsCellID        = nullptr;      // saturated LG ADC (CAEN) frequency vs cellID
  TH1D* hSaturatedLG                = nullptr;      // saturated LG ADC (CAEN) frequency per event
  TH1D* hLGHGCorrOutsideBoundCellID = nullptr;      // LG/HG outside expectation frequency vs cellID
  TH1D* hNCellsLGHGCorrOutsideBound = nullptr;      // Nr. of cells outside expectation for LG/HG per event  
  std::vector<TH2D*> h2DTotLGROvsLGHGCheck(setup->GetNMaxROUnit()+1);  // total LG vs LG/HG outside expectation  (with value)
  std::vector<TH2D*> h2DTotLGROvsLGHGCheckNCells(setup->GetNMaxROUnit()+1);  // total LG vs LG/HG outside expectation Number of cells
  
  // HGCROC only
  TH2D* hspectraTotvsCellID         = nullptr;      // all cells raw TOT vs cell ID
  TH2D* hspectraTotvsCellIDNoise    = nullptr;      // noise trigger flagged raw TOT vs cell ID
  TH1D* hSaturatedTOTCellID         = nullptr;      // saturated TOT (HGCROC) frequency vs cell ID
  TH1D* hSaturatedTOT               = nullptr;      // saturated TOT (HGCROC) frequency per event
  TH2D* hspectraTOAvsCellID         = nullptr;      // raw TOA vs cell ID
  TH2D* hSampleTOAVsCellID          = nullptr;      // nSample TOA vs cell ID
  TH1D* hSampleTOA                  = nullptr;      // nSample TOA all cells
  TH2D* hTOANsVsCellID              = nullptr;      // linearized TOA (ns) vs cellID
  TH2D* hTOACorrNsVsCellID          = nullptr;      // corrected linearized TOA (ns) vs cellID
  std::vector<std::array<TH2D*, 2>> h2DToAvsnSample(setup->GetNMaxROUnit()+1);           // ToA vs nSample TOA per readout unit half
  std::vector<std::array<TH2D*, 2>> h2DWaveFormHalfAsicAll(setup->GetNMaxROUnit()+1);    // ToA corrected Waveform per readout unit half
  std::vector<std::array<TProfile*, 2>> hWaveFormHalfAsicAll(setup->GetNMaxROUnit()+1);  // profile of ToA corrected Waveform per readout unit half
  
  //Create 1D Histos for Delta time
  TH1D* hDeltaTime = new TH1D("hDeltaTime", "Time Difference between Events; Delta Time (#mus); Counts", 2000, 0, 100000);
  hDeltaTime->SetDirectory(0);
  
  // create HG and LG histo's per channel
  if (typeRO == ReadOut::Type::Caen) {
    hspectraHGvsCellID               = new TH2D( "hspectraHG_vsCellID","ADC spectrum High Gain vs CellID; cell ID; ADC_{HG} (arb. units)   ; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,0,4000);
    hspectraHGvsCellID->SetDirectory(0);
    hSaturatedADCvsCellID            = new TH1D( "hSaturatedHGvsCellID","ADC High Gain saturated CellID; cell ID; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hSaturatedADCvsCellID->SetDirectory(0);
    hSaturatedADC                    = new TH1D( "hSaturatedADC","ADC High Gain saturated per event; #cells; counts ",
                                                setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5);
    hSaturatedADC->SetDirectory(0);
    hspectraHGCorrvsCellID           = new TH2D( "hspectraHGCorr_vsCellID","ADC spectrum High Gain corrected vs CellID; cell ID; ADC_{HG} (arb. units)  ; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,-200,3800);
    hspectraHGCorrvsCellID->SetDirectory(0);
    hspectraHGCorrvsCellIDNoise      = new TH2D( "hspectraHGCorr_vsCellID_Noise","ADC spectrum High Gain corrected vs CellID Noise; cell ID; ADC_{HG} (arb. units)  ; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,-200,3800);
    hspectraHGCorrvsCellIDNoise->SetDirectory(0);
    hspectraLGvsCellID               = new TH2D( "hspectraLG_vsCellID","ADC spectrum Low Gain vs CellID; cell ID; ADC_{LG} (arb. units)  ; counts",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,0,4000);
    hspectraLGvsCellID->SetDirectory(0);
    hspectraLGCorrvsCellID           = new TH2D( "hspectraLGCorr_vsCellID","ADC spectrum Low Gain corrected vs CellID; cell ID; ADC_{LG} (arb. units)  ; counts  ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,-200,3800);
    hspectraLGCorrvsCellID->SetDirectory(0);
    hspectraLGCorrvsCellIDNoise      = new TH2D( "hspectraLGCorr_vsCellID_Noise","ADC spectrum Low Gain corrected vs CellID Noise; cell ID; ADC_{LG} (arb. units)  ; counts  ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4000,-200,3800);
    hspectraLGCorrvsCellIDNoise->SetDirectory(0);
    hSaturatedLGvsCellID            = new TH1D( "hSaturatedLGvsCellID","ADC spectrum Low Gain saturated CellID; cell ID; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hSaturatedLGvsCellID->SetDirectory(0);
    hSaturatedLG                    = new TH1D( "hSaturatedLG","ADC Low Gain saturated per event; #cells; counts ",
                                                setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5);
    hSaturatedLG->SetDirectory(0);
    hLGHGCorrOutsideBoundCellID     = new TH1D( "hLGHGCorrOutsideBoundCellID","LG/HG outside limits CellID; cell ID; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hLGHGCorrOutsideBoundCellID->SetDirectory(0);
    hNCellsLGHGCorrOutsideBound     = new TH1D( "hNCellsLGHGCorrOutsideBound","LG/HG outside limits per event; #cells; counts ",
                                                setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5);
    hNCellsLGHGCorrOutsideBound->SetDirectory(0);
    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
        h2DTotLGROvsLGHGCheck[ro]    = new TH2D(Form("h2DTotLGROvsLGHGCheck_CAENRO_%d",ro),
                                              Form("#Sigma LG vs (HG/LG_{HG equiv}-1) CAEN RO: %d ; #Sigma LG RO %d; HG/LG_{HG equiv}-1",ro, ro), 50000/10,-0.5,50000,200,-0.5,1.5);
        h2DTotLGROvsLGHGCheck[ro]->SetDirectory(0);
        h2DTotLGROvsLGHGCheckNCells[ro]    = new TH2D(Form("h2DTotLGROvsLGHGCheckNCells_CAENRO_%d",ro),
                                              Form("#Sigma LG vs (HG/LG_{HG equiv}-1) CAEN RO: %d ; #Sigma LG RO %d; #NCells",ro, ro), 50000/10,-0.5,50000,200,-0.5,1.5);
        h2DTotLGROvsLGHGCheckNCells[ro]->SetDirectory(0);
    }
  } else if (typeRO == ReadOut::Type::Hgcroc) {
    hspectraHGvsCellID               = new TH2D( "hspectraHG_vsCellID","ADC spectrum vs CellID; cell ID; ADC (arb. units); counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 1100,-40.5,1100-40.5);
    hspectraHGvsCellID->SetDirectory(0);
    hSaturatedADCvsCellID            = new TH1D( "hSaturatedADCvsCellID","ADC saturated CellID; cell ID; counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hSaturatedADCvsCellID->SetDirectory(0);
    hSaturatedADC                    = new TH1D( "hSaturatedADC","ADC saturated per event; #cells; counts ",
                                                setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5);
    hSaturatedADC->SetDirectory(0);    
    hspectraHGCorrvsCellIDNoise      = new TH2D( "hspectraHGCorr_vsCellID_Noise","ADC spectrum vs CellID Noise; cell ID; ADC (arb. units); counts ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 400,-40.5,400-40.5);
    hspectraHGCorrvsCellIDNoise->SetDirectory(0);
    hspectraTotvsCellID              = new TH2D( "hspectraTot_vsCellID","Tot vs CellID; cell ID; Tot (arb. units); counts  ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4096,0,4096);
    hspectraTotvsCellID->SetDirectory(0);
    hspectraTotvsCellIDNoise      = new TH2D( "hspectraTot_vsCellID_Noise","Tot vs CellID Noise; cell ID; Tot (arb. units); counts  ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 4096,0,4096);
    hspectraTotvsCellIDNoise->SetDirectory(0);
    hSaturatedTOTCellID              = new TH1D( "hSaturatedTOTCellID","TOT Saturated CellID; cell ID; Saturated cells  ",
                                                setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5);
    hSaturatedTOTCellID->SetDirectory(0);
    hSaturatedTOT                    = new TH1D( "hSaturatedTOT","TOT saturated per event; #cells; counts ",
                                                setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5);
    hSaturatedTOT->SetDirectory(0);    
    
    hspectraTOAvsCellID      = new TH2D( "hspectraTOAvsCellID","TOA spectrums CellID; cell ID; TOA (arb. units) ",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 1024,0,1024);
    hspectraTOAvsCellID->SetDirectory(0);
    hSampleTOAVsCellID       = new TH2D( "hSampleTOAvsCellID","#sample ToA; cell ID; #sample TOA",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, it->second.samples,0,it->second.samples);
    hSampleTOAVsCellID->SetDirectory(0);
    hSampleTOA                = new TH1D( "hSampleTOA","#sample ToA; #sample TOA",
                                              it->second.samples,0,it->second.samples);
    hSampleTOA->SetDirectory(0);  
    hTOANsVsCellID            = new TH2D( "hTOANsVsCellID","ToA (ns); cell ID; ToA (ns)",
                                      setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 500,-250,0);
    hTOANsVsCellID->SetDirectory(0);
    hTOACorrNsVsCellID        = new TH2D( "hTOACorrNsVsCellID","ToA (ns); cell ID; ToA (ns)",
                                      setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 500,-250,0);
    hTOACorrNsVsCellID->SetDirectory(0);
    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
      for (int h = 0; h< 2; h++){
        h2DToAvsnSample[ro][h]    = new TH2D(Form("h2DTOASample_Asic_%d_Half_%d",ro,h),
                                              Form("Sample vs TOA %d %d; TOA (arb. units); #sample",ro,h), 1024/8,0,1024,it->second.samples,0,it->second.samples);
        h2DToAvsnSample[ro][h]->SetDirectory(0);
        hWaveFormHalfAsicAll[ro][h]    = new TProfile(Form("WaveForm_Asic_%d_Half_%d",ro,h),
                                          Form("ADC-TOA correlation %d %d;  t (ns) ; ADC (arb. units)",ro,h),550,-50,500);
        hWaveFormHalfAsicAll[ro][h]->SetDirectory(0);
        h2DWaveFormHalfAsicAll[ro][h]  = new TH2D(Form("h2DWaveForm_Asic_%d_Half_%d",ro,h),
                                          Form("2D ADC vs TOA %d %d;  t (ns) ; ADC (arb. units)",ro,h), 
                                            550,-50,500, 1044/4, -20, 1024);      
        h2DWaveFormHalfAsicAll[ro][h]->SetDirectory(0);
      }
    }
  }
  // Calibrated energy for cell
  TH2D* hspectraEnergyvsCellID  = new TH2D( "hspectraEnergy_vsCellID","Energy vs CellID; cell ID; E (mip eq./tile); counts",
                                            setup->GetMaxCellID()+1, -0.5, setup->GetMaxCellID()+1-0.5, 6000,0,200);
  hspectraEnergyvsCellID->SetDirectory(0);
  // Summed energy in event vs number of active cells
  TH2D* hspectraEnergyTotvsNCells  = new TH2D( "hspectraTotEnergy_vsNCells","Energy vs CellID; N_{Cells}; E_{tot} (mip eq./tile); counts",
                                            setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5, 6000,0,1000);
  hspectraEnergyTotvsNCells->SetDirectory(0);
  // Summed energy in event vs number of active cells not noise flagged
  TH2D* hspectraEnergyTotvsNCellsNoNoise  = new TH2D( "hspectraTotEnergy_vsNCells_NoNoise","Energy vs CellID; N_{Cells}; E_{tot} (mip eq./tile); counts",
                                            setup->GetNActiveCells()+1, -0.5, setup->GetNActiveCells()+1-0.5, 6000,0,1000);
  hspectraEnergyTotvsNCellsNoNoise->SetDirectory(0);
  // Summed energy in event vs number of active cells with cell above mip threshold
  TH2D* hspectraEnergyTotvsNCellsST  = new TH2D( "hspectraTotEnergy_vsNCellsST","Energy vs CellID; N_{Tiles}; E_{tot} (mip eq./tile); counts",
                                            (setup->GetNActiveCells()*5)+1, -0.5, (setup->GetNActiveCells()*10)+1-0.5, 6000,0,1000);
  hspectraEnergyTotvsNCellsST->SetDirectory(0);
  
  std::map<int,TileSpectra> hSpectra;
  std::map<int, TileSpectra>::iterator ithSpectra;
  std::map<int,TileSpectra> hSpectraLocalTrigg;
  std::map<int, TileSpectra>::iterator ithSpectraLocalTrigg;
  std::map<int,TileSpectra> hSpectraNoise;
  std::map<int, TileSpectra>::iterator ithSpectraNoise;
  std::map<int,TileSpectra> hSpectraNotNoise;
  std::map<int, TileSpectra>::iterator ithSpectraNotNoise;
  
  // entering histoOutput file
  RootOutputHist->mkdir("IndividualCells");
  RootOutputHist->cd("IndividualCells");
  RootOutputHist->mkdir("IndividualCellsNoise");
  RootOutputHist->cd("IndividualCellsNoise");
  RootOutputHist->mkdir("IndividualCellsLocalTrigg");
  RootOutputHist->cd("IndividualCellsLocalTrigg");

  RootOutput->cd();
  
  //=============================================================================================
  // Setup general variables for analysis
  //=============================================================================================
  int actCh1st                = 0;
  double averageScale         = calib.GetAverageScaleHigh(actCh1st);
  int actChalt                = 0;
  double averageNTiles        = 0.;
  double averageScalePerTile  = calib.GetAverageScaleHighPerSingleLayer(actChalt, averageNTiles);
  // variable per single tile for possible summed output
  double avLGHGCorr           = calib.GetAverageLGHGCorr();
  double avLGHGCorrOff        = calib.GetAverageLGHGCorrOff();
  
  int actCh1stL                = 0;
  double averageScaleL        = 0;
  int actChaltL               = 0;
  double averageNTilesL       = 0.;
  double averageLScalePerTile = 0.;
  if (typeRO == ReadOut::Type::Caen){
    averageScaleL        = calib.GetAverageScaleLow(actCh1stL);
    averageLScalePerTile = calib.GetAverageScaleLowPerSingleLayer(actChaltL, averageNTilesL);
  }
  // print out key calib variables
  if (typeRO == ReadOut::Type::Caen){
    std::cout << "average HG mip: " << averageScale << "\t per tile: " << averageScalePerTile<< "\t active ch: "<< actCh1st<< std::endl;
    std::cout << "average LG mip: " << averageScaleL <<"\t per tile: " << averageLScalePerTile<< "\t active ch: "<< actCh1stL<< std::endl;
  } else if (typeRO == ReadOut::Type::Hgcroc){
    std::cout << "average HG mip: " << averageScale << "\t per tile: " << averageScalePerTile << "\t active ch: "<< actCh1st<< "\t average Ntiles for calib: "<< averageNTiles << std::endl;
  }
  
  // Set correct calib scale for trigger eval
  double calibScale           = 0;
  if (typeRO == ReadOut::Type::Caen ){
    // LG scale as evaluated from fits
    if (calibOption == 0){
      calibScale  = averageLScalePerTile;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all LG evaluated fits, averages is: " << calibScale << std::endl;
    // LG scale calc from HG
    } else if (calibOption == 1){
      calibScale  = (averageScalePerTile-avLGHGCorrOff)/avLGHGCorr;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all HG evaluated fits and calculates LG equivalent, averages is: " << calibScale << std::endl;
    // HG scale as evaluated from fits
    } else if (calibOption >= 2){
      calibScale  = averageScalePerTile;
      std::cout << "Estimating triggers using calib option " << calibOption << ". This uses the average of all HG evaluated fits, averages is: " << calibScale << std::endl;
    } else {
      std::cout << "This calib option is unknown: " << calibOption << " *************** ABORTING!!!!" << std::endl;
      return false;
    }
  } else {
    calibScale  = averageScalePerTile;
    std::cout << " Calibrating using average ADC max fits, averages is: " << calibScale << std::endl;
  }

  // setup local trigger sel
  TRandom3* rand    = new TRandom3();
  Int_t localTriggerTiles     = 4;
  if (yearData == 2023){
    localTriggerTiles         = 6;
  }
  double factorMinTrigg       = 0.8;
  double factorMinTriggNoise  = 0.2;
  double factorMaxTrigg       = 2.5;
  if (yearData == 2023){
    factorMinTrigg            = 0.9;
    factorMaxTrigg            = 2.;
  }
  int corrHGADCSwap           = 3500;
  int evts=TdataIn->GetEntries();
  if (maxEvents == -1){
    maxEvents                 = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }
  int outCount                = 5000;
  if (evts < 10000)
    outCount                  = 500;
  
  int nLocalNoiseTriggs       = 0;
  int nLocalMuonTriggs        = 0;
  
  if (EventCleanup == 1){
    std::cout << "==============================================================================" << std::endl;
    std::cout << "==============================================================================" << std::endl;
    if (calib.GetAverageScaleHigh() != -10000 ){
      std::cout << "resetting rejection thresholds with average HG Scale" << std::endl;
      cleanupLGTh   =  ((calib.GetAverageScaleHigh()-calib.GetAverageLGHGCorrOff())/calib.GetAverageLGHGCorr() )* 2.5;
      cleanupHGTh   =  calib.GetAverageScaleHigh()*1.5;
    }
    std::cout << "Thresholds for rejections: \t LG: " << cleanupLGTh << "\t HG: " << cleanupHGTh << std::endl;
    std::cout << "==============================================================================" << std::endl;
    std::cout << "==============================================================================" << std::endl;
  }
  int rejectedEvents  = 0;

  double last_time = 0;
  double DeltaTime = 1000000000;

  //==================================================================================
  // setup waveform builder for HGCROC data
  //==================================================================================
  waveform_fit_base *waveform_builder = nullptr;
  if (GetHGCROCOptInteg() == 1 || GetHGCROCOptInteg() == 101){
    waveform_builder = new max_sample_fit_n_integ(GetHGCROCNSampleInteg());
  } else {
    waveform_builder = new max_sample_fit();
  }
      
  //=============================================================================================
  // Run over all events in tree
  //=============================================================================================
  for(int i=0; i<evts && i < maxEvents; i++){
    if(debug==1000){
        std::cerr<<event.GetTimeStamp()<<std::endl;
      }
    TdataIn->GetEntry(i);
    if (i%outCount == 0 && debug > 0) std::cout << "Reading " <<  i << " / " << evts << " events" << std::endl;
    
    bool bREvent = false;
    if (EventCleanup == 1){
      if (!event.CheckEventIntegrity(calib, cleanupLGTh, cleanupHGTh)){
        rejectedEvents++;
        bREvent = true;
        continue;
      }
    }

    // check delta timing
    // Find and fill delta time
    double current_time = event.GetTimeStamp();
    if(last_time != 0){
      DeltaTime = current_time - last_time;
      if (debug == 1000){
        std::cerr<< "current timestamp: "<< current_time<<std::endl;
      }
    }
    if (DeltaTime == 0){
      if(debug == 1001){
        std::cerr<< "Run Number: " << runNr <<"      Event Number: "<< i << std::endl;
        std::cerr<< "Previous Timestamp (us): "<< last_time <<"      Current Timestamp: "<< current_time<<std::endl;
      }
    }
    // Provisioning for cut based on DeltaTime range
    // if(DeltaTime < timemin || DeltaTime > timemax){
    //   //std::cout<<"event rejected:"<< i <<std::endl;
    //   last_time = current_time;
    //   continue;
    // }
    hDeltaTime->Fill(DeltaTime);
    last_time = current_time;

    
    // event based counters and sums
    double Etot         = 0;    // total energy in event
    int nCells          = 0;    // NCells in event
    int nCellsST        = 0;    // Ncells single tile equivalent
    double EtotNoNoise  = 0;    // total enegy without noise flagged cells
    int nCellsNoNoise   = 0;    // Ncells without noise flagged cells
    int satCellsADC     = 0;    // number of cells saturating ADC (HG - CAEN, ADC - HGCROC)
    int satCellsTOT     = 0;    // number of cells saturating TOT (HGCROC)
    int satCellsADCLG   = 0;    // number of cells saturating LG ADC (CAEN)
    int lghgFailCells   = 0;    // number of cells incongruent with expected LG-HG correlation (CAEN)
    //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    // Single tile processing 
    //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
    for(int j=0; j<event.GetNTiles(); j++){
      // tile energy
      double energy = 0;      
      // calculate trigger primitives
      bool localMuonTrigg   = false;
      bool localNoiseTrigg  = false;

      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // CAEN treatment
      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        // remove bad channels from output
        if (calib.GetBCCalib() && calib.GetBadChannel(aTile->GetCellID())!= 3 ){
          event.RemoveTile(aTile);
          j--;        
          continue;
        }
        
        // --------------------------------------------------------------------------------------------------------------
        // calculate corrected variables
        // --------------------------------------------------------------------------------------------------------------
        double corrHG = aTile->GetADCHigh()-calib.GetPedestalMeanH(aTile->GetCellID());
        double corrLG = aTile->GetADCLow()-calib.GetPedestalMeanL(aTile->GetCellID());
        double corrLG_HGeq = corrLG*calib.GetLGHGCorr(aTile->GetCellID()) + calib.GetLGHGCorrOff(aTile->GetCellID());
        
        // --------------------------------------------------------------------------------------------------------------
        // check whehter HG or LG saturated
        // --------------------------------------------------------------------------------------------------------------
        if(aTile->IsSaturatedADCHigh()){
          satCellsADC++;
          hSaturatedADCvsCellID->Fill(aTile->GetCellID());
        }
        if(aTile->IsSaturatedADCLow()){
          satCellsADCLG++;
          hSaturatedLGvsCellID->Fill(aTile->GetCellID());
        }
        // check if lg - hg correlation falls within acceptable bounds
        bool lghgRatioAcceptable    = false;
        double lghgRatio            = (corrHG/corrLG_HGeq) - 1;
        if (TMath::Abs(lghgRatio) < 0.3)
          lghgRatioAcceptable       = true;
        bool isHGSatAndLGAcceptable = false;
        if (aTile->IsSaturatedADCHigh()){
          // has LG has to be at least in acceptable region
          if (corrLG > 3500/calib.GetLGHGCorr(aTile->GetCellID())){
            isHGSatAndLGAcceptable  = true;
            lghgRatioAcceptable     = true;
          }
        }
          
        if (!lghgRatioAcceptable && corrLG > 10*calib.GetPedestalSigL(aTile->GetCellID())){
          lghgFailCells++;
          hLGHGCorrOutsideBoundCellID->Fill(aTile->GetCellID());
        }

        // --------------------------------------------------------------------------------------------------------------
        // Switching for calibration options
        // --------------------------------------------------------------------------------------------------------------
        // Using LG only with mip scale from HG scaled to LG 
        // --------------------------------------------------------------------------------------------------------------  
        if (calibOption == 0){
          if(corrLG/calib.GetScaleLow(aTile->GetCellID()) > minMipFrac)
            energy=corrLG/calib.GetScaleLow(aTile->GetCellID());
        // --------------------------------------------------------------------------------------------------------------
        // Using LG only with mip scale from HG scaled to LG 
        // --------------------------------------------------------------------------------------------------------------  
        } else if (calibOption == 1){
          if(corrLG/calib.GetCalcScaleLowAlter(aTile->GetCellID()) > minMipFrac) 
            energy=corrLG/calib.GetCalcScaleLowAlter(aTile->GetCellID());
        // --------------------------------------------------------------------------------------------------------------  
        // Stiching signal from HG and LG, using respective mip fits for calibration
        // --------------------------------------------------------------------------------------------------------------
        } else if (calibOption == 2){
          if(corrHG<corrHGADCSwap){
            if(corrHG/calib.GetScaleHigh(aTile->GetCellID()) > minMipFrac){
              energy=corrHG/calib.GetScaleHigh(aTile->GetCellID());
            }
          } else {
            energy=corrLG/calib.GetScaleLow(aTile->GetCellID());
          }          
          if (debug > 1 && corrHG >= corrHGADCSwap-100 && corrHG < 4000-calib.GetPedestalMeanH(aTile->GetCellID())){
              std::cout << "-> Cell ID: " <<  aTile->GetCellID() << "\t HG\t" << corrHG << "\t" << corrHG/calib.GetScaleHigh(aTile->GetCellID()) << "\t LG \t" << corrLG << "\t" <<  corrLG/calib.GetCalcScaleLow(aTile->GetCellID()) << "\t"<< corrLG/calib.GetScaleLow(aTile->GetCellID()) << "\t delta: \t"<< corrHG/calib.GetScaleHigh(aTile->GetCellID())-(corrLG/calib.GetCalcScaleLow(aTile->GetCellID())) << "\tLGHG\t" << calib.GetLGHGCorr(aTile->GetCellID())<< std::endl;
          }
        // --------------------------------------------------------------------------------------------------------------
        // Stiching signal from HG and LG, using respective HG mip fits for calibration & scaled LG
        // --------------------------------------------------------------------------------------------------------------
        } else if (calibOption == 3){
          if(corrHG<corrHGADCSwap){
            if(corrHG/calib.GetScaleHigh(aTile->GetCellID()) > minMipFrac){
              energy=corrHG/calib.GetScaleHigh(aTile->GetCellID());
            }
          } else {
            // use calculation with offset for LG Scale calculation
            energy=corrLG/calib.GetCalcScaleLowAlter(aTile->GetCellID());
          } 
        }
        // --------------------------------------------------------------------------------------------------------------
        // check if you need to rerun the trigger
        // --------------------------------------------------------------------------------------------------------------
        if (!UseLocTriggFromFile()){
          // running triggers evaluation
          aTile->SetLocalTriggerPrimitive(event.CalculateLocalMuonTrigg(calib, rand, aTile->GetCellID(), localTriggerTiles, avLGHGCorr, calibOption));
          aTile->SetLocalTriggerBit(0);
          localMuonTrigg   = event.InspectIfLocalMuonTrigg(aTile->GetCellID(), calibScale, factorMinTrigg, factorMaxTrigg);
          localNoiseTrigg  = event.InspectIfNoiseTrigg(aTile->GetCellID(), calibScale, factorMinTriggNoise);
          if (localMuonTrigg) aTile->SetLocalTriggerBit(1);
          if (localNoiseTrigg) aTile->SetLocalTriggerBit(2);
        // --------------------------------------------------------------------------------------------------------------            ;
        // trigger decision taken from input file
        // --------------------------------------------------------------------------------------------------------------
        } else {
          if (aTile->GetLocalTriggerBit() == 2)  localNoiseTrigg  = true;
          // reeval muon trigger based on updated values
          localMuonTrigg  = event.InspectIfLocalMuonTrigg(aTile->GetCellID(), calibScale, factorMinTrigg, factorMaxTrigg);
          if (localMuonTrigg) aTile->SetLocalTriggerBit(1);
        }
        
        // --------------------------------------------------------------------------------------------------------------
        // filling QA histograms
        // --------------------------------------------------------------------------------------------------------------
        hspectraHGvsCellID->Fill(aTile->GetCellID(), aTile->GetADCHigh());
        hspectraLGvsCellID->Fill(aTile->GetCellID(), aTile->GetADCLow());
        hspectraHGCorrvsCellID->Fill(aTile->GetCellID(), corrHG);
        hspectraLGCorrvsCellID->Fill(aTile->GetCellID(), corrLG);
        
        if (localNoiseTrigg){
          hspectraHGCorrvsCellIDNoise->Fill(aTile->GetCellID(), corrHG);
          hspectraLGCorrvsCellIDNoise->Fill(aTile->GetCellID(), corrLG);        
        }
        // --------------------------------------------------------------------------------------------------------------
        // spectra (all cells)
        // --------------------------------------------------------------------------------------------------------------
        ithSpectra=hSpectra.find(aTile->GetCellID());
        if(ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[aTile->GetCellID()]=TileSpectra("Calibrate",1,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[aTile->GetCellID()].FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
          RootOutput->cd();
        }

        // --------------------------------------------------------------------------------------------------------------
        // spectra for local muon triggers
        // --------------------------------------------------------------------------------------------------------------
        if (localMuonTrigg){
          nLocalMuonTriggs++;
          ithSpectraLocalTrigg=hSpectraLocalTrigg.find(aTile->GetCellID());
          if(ithSpectraLocalTrigg!=hSpectraLocalTrigg.end()){
            ithSpectraLocalTrigg->second.FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
          } else {
            RootOutputHist->cd("IndividualCellsLocalTrigg");
            hSpectraLocalTrigg[aTile->GetCellID()]=TileSpectra("CalibrateLocalTrigg",1,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraLocalTrigg[aTile->GetCellID()].FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
            RootOutput->cd();
          }
        }
        // --------------------------------------------------------------------------------------------------------------
        // spectra for local noise triggers
        // --------------------------------------------------------------------------------------------------------------
        if (localNoiseTrigg){
          nLocalNoiseTriggs++;
          ithSpectraNoise=hSpectraNoise.find(aTile->GetCellID());
          if(ithSpectraNoise!=hSpectraNoise.end()){
            ithSpectraNoise->second.FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
          } else {
            RootOutputHist->cd("IndividualCellsNoise");
            hSpectraNoise[aTile->GetCellID()]=TileSpectra("CalibrateNoise",1,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraNoise[aTile->GetCellID()].FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
            RootOutput->cd();
          }
        // --------------------------------------------------------------------------------------------------------------
        // spectra for not local noise triggers
        // --------------------------------------------------------------------------------------------------------------
        } else {
          ithSpectraNotNoise=hSpectraNotNoise.find(aTile->GetCellID());
          if(ithSpectraNotNoise!=hSpectraNotNoise.end()){
            ithSpectraNotNoise->second.FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
          } else {
            RootOutputHist->cd("IndividualCellsNoise");
            hSpectraNotNoise[aTile->GetCellID()]=TileSpectra("CalibrateNotNoise",1,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraNotNoise[aTile->GetCellID()].FillExtCAEN(corrLG,corrHG,energy,corrLG_HGeq);
            RootOutput->cd();
          }          
        }
        // --------------------------------------------------------------------------------------------------------------
        // how many cells do I have not tagged as pure noise?
        // --------------------------------------------------------------------------------------------------------------
        if (!localNoiseTrigg){
          EtotNoNoise  = EtotNoNoise+energy; 
          nCellsNoNoise++;
        }
        // --------------------------------------------------------------------------------------------------------------
        // reject cell if not above minimum threshold
        // --------------------------------------------------------------------------------------------------------------
        if(energy > minMipFrac){ 
          aTile->SetE(energy);
          hspectraEnergyvsCellID->Fill(aTile->GetCellID(), energy);
          Etot=Etot+energy;
          nCells++;
        // --------------------------------------------------------------------------------------------------------------
        // delete tile if pure noise, cleanup
        // --------------------------------------------------------------------------------------------------------------
        } else {
          event.RemoveTile(aTile);
          j--;
        }
        
      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      // HGCROC treatment
      //++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
      } else if (typeRO == ReadOut::Type::Hgcroc){
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        // remove bad channels from output
        if (calib.GetBCCalib() && calib.GetBadChannel(aTile->GetCellID())!= 3 ){
          event.RemoveTile(aTile);
          j--;        
          continue;
        }
        
        // get pedestal values from calib object
        double ped = calib.GetPedestalMeanL(aTile->GetCellID()); // ped based on waveform fit
        if (ped == -1000){
          ped = calib.GetPedestalMeanH(aTile->GetCellID());      // ped based on first sample fit
          if (ped == -1000){
            ped = aTile->GetPedestal();              // event-by-event first sample
          }
        }
        // reevaluate waveform
        waveform_builder->set_waveform(aTile->GetADCWaveform());
        waveform_builder->fit_with_average_ped(ped);
        aTile->SetIntegratedADC(waveform_builder->get_E());
        aTile->SetPedestal(waveform_builder->get_pedestal());

        double adc = aTile->GetIntegratedADC();
        double tot = aTile->GetRawTOT();
        double toa = aTile->GetRawTOA();
        bool hasTOA     = false;
        bool hasTOT     = false;
        
        // check if we have a toa
        if (toa > 0)
          hasTOA        = true;
        // check if we have a tot
        if (tot > 0)
          hasTOT        = true;
        // obtain toa shift corrected values
        Int_t nSampTOA  = aTile->GetFirstTOASample();        
        double toaNs      = (double)aTile->GetLinearizedRawTOA()*aTile->GetTOATimeResolution();
        double toaCorrNs  = toaNs;
        Int_t nOffEmpty   = 2;
        if (calib.GetToAOff(aTile->GetCellID()) != -1000.){
          // correct ToA sample and return correct nSampleTOA
          nSampTOA      = aTile->SetCorrectedTOA(calib.GetToAOff(aTile->GetCellID())); 
          toaCorrNs     = (double)(aTile->GetCorrectedTOA())*aTile->GetTOATimeResolution();;
        }

        // temporarily only calibrate with adc & average Scale
        // double tempE = adc/averageScale; 
        double energy      = adc/(calib.GetScaleHighPerSingleLayer(aTile->GetCellID()) );
        double energySeg  = adc/(calib.GetScaleHigh(aTile->GetCellID()) );

        if (debug > 1 && adc >= 900 ){
            std::cout << "----> High ADC Cell ID: " <<  aTile->GetCellID() << "\t ADC\t" << adc << "\t" <<  "\t Tot \t" << tot << "\t toa\t"  <<  toa<< std::endl;
        }
        if (debug > 1 && tot >= 0 ){
            std::cout << "----> Tot fired Cell ID: " <<  aTile->GetCellID() << "\t ADC\t" << adc << "\t" <<  "\t Tot \t" << tot << "\t toa\t"  <<  toa<< std::endl;
        }
        // calculate local trigger primitives
        if (!UseLocTriggFromFile()){
          aTile->SetLocalTriggerPrimitive(event.CalculateLocalMuonTrigg(calib, rand, aTile->GetCellID(), localTriggerTiles, 0., 0));
          aTile->SetLocalTriggerBit(0);
          localMuonTrigg   = event.InspectIfLocalMuonTrigg(aTile->GetCellID(), calibScale, factorMinTrigg, factorMaxTrigg);
          localNoiseTrigg  = event.InspectIfNoiseTrigg(aTile->GetCellID(), calibScale, factorMinTriggNoise);
          if (localMuonTrigg) aTile->SetLocalTriggerBit(1);
          if (localNoiseTrigg) aTile->SetLocalTriggerBit(2);
        // trigger decision taken from inout file
        } else {
          if (aTile->GetLocalTriggerBit() == 2)  localNoiseTrigg  = true;
          // reeval muon trigger based on updated values
          localMuonTrigg  = event.InspectIfLocalMuonTrigg(aTile->GetCellID(), calibScale, factorMinTrigg, factorMaxTrigg);
          if (localMuonTrigg) aTile->SetLocalTriggerBit(1);
        }
        
        hspectraHGvsCellID->Fill(aTile->GetCellID(), adc);
        if(hasTOT)  hspectraTotvsCellID->Fill(aTile->GetCellID(), tot);
        if(aTile->IsSaturatedADC()){
          satCellsADC++;
          hSaturatedTOTCellID->Fill(aTile->GetCellID());
        }
        if(aTile->IsSaturatedTOT()){
          satCellsTOT++;
          hSaturatedTOTCellID->Fill(aTile->GetCellID());
        }
        if (localNoiseTrigg){
          hspectraHGCorrvsCellIDNoise->Fill(aTile->GetCellID(), adc);
          if(hasTOT) hspectraTotvsCellIDNoise->Fill(aTile->GetCellID(), tot);        
        }
        
        Int_t asic      = setup->GetROunit(aTile->GetCellID());
        Int_t roCh      = setup->GetROchannel(aTile->GetCellID());
        if (hasTOA){
          hspectraTOAvsCellID->Fill(aTile->GetCellID(),toa);
          hSampleTOAVsCellID->Fill(aTile->GetCellID(),nSampTOA);
          hSampleTOA->Fill(nSampTOA);
          hTOANsVsCellID->Fill(aTile->GetCellID(),toaNs);
          hTOACorrNsVsCellID->Fill(aTile->GetCellID(),toaCorrNs);
          // fill overview hists for half asics
          h2DToAvsnSample[asic][int(roCh/36)]->Fill(toa, nSampTOA);
          for (int k = 0; k < (int)(aTile->GetADCWaveform()).size(); k++ ){
            double timetemp = ((k+nOffEmpty)*1024 + (double)aTile->GetCorrectedTOA())*aTile->GetTOATimeResolution() ;
            hWaveFormHalfAsicAll[asic][int(roCh/36)]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
            h2DWaveFormHalfAsicAll[asic][int(roCh/36)]->Fill(timetemp,(aTile->GetADCWaveform()).at(k)-ped);
          }          
        }        

        ithSpectra=hSpectra.find(aTile->GetCellID());
        if(ithSpectra!=hSpectra.end()){
          ithSpectra->second.FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
        } else {
          RootOutputHist->cd("IndividualCells");
          hSpectra[aTile->GetCellID()]=TileSpectra("Calibrated",2,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
          hSpectra[aTile->GetCellID()].FillExtHGCROC(adc,toa,tot,nSampTOA,-1);
          RootOutput->cd();
        }

        if(localMuonTrigg) nLocalMuonTriggs++;
        
        ithSpectraLocalTrigg=hSpectraLocalTrigg.find(aTile->GetCellID());
        if(ithSpectraLocalTrigg!=hSpectraLocalTrigg.end()){
          if (localMuonTrigg) ithSpectraLocalTrigg->second.FillHGCROC(adc,toa,tot);
          ithSpectraLocalTrigg->second.FillTrigger(aTile->GetLocalTriggerPrimitive());
        } else {
          RootOutputHist->cd("IndividualCellsLocalTrigg");
          hSpectraLocalTrigg[aTile->GetCellID()]=TileSpectra("CalibratedLocalTrigg",aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
          if (localMuonTrigg) hSpectraLocalTrigg[aTile->GetCellID()].FillHGCROC(adc,toa,tot);
          hSpectraLocalTrigg[aTile->GetCellID()].FillTrigger(aTile->GetLocalTriggerPrimitive());
          RootOutput->cd();
        }
      
        if (localNoiseTrigg){
          nLocalNoiseTriggs++;
          ithSpectraNoise=hSpectraNoise.find(aTile->GetCellID());
          if(ithSpectraNoise!=hSpectraNoise.end()){
            ithSpectraNoise->second.FillHGCROC(adc,toa,tot);
          } else {
            RootOutputHist->cd("IndividualCellsNoise");
            hSpectraNoise[aTile->GetCellID()]=TileSpectra("CalibratedNoise",2,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraNoise[aTile->GetCellID()].FillHGCROC(adc,toa,tot);
            RootOutput->cd();
          }
        } else {
          ithSpectraNotNoise=hSpectraNotNoise.find(aTile->GetCellID());
          if(ithSpectraNotNoise!=hSpectraNotNoise.end()){
            ithSpectraNotNoise->second.FillHGCROC(adc,toa,tot);
          } else {
            RootOutputHist->cd("IndividualCells");
            hSpectraNotNoise[aTile->GetCellID()]=TileSpectra("CalibratedNotNoise",2,aTile->GetCellID(),calib.GetTileCalib(aTile->GetCellID()),event.GetROtype(), nSampleHGCROCInt, debug);
            hSpectraNotNoise[aTile->GetCellID()].FillHGCROC(adc,toa,tot);
            RootOutput->cd();
          }
          
        }
        
        if (!localNoiseTrigg){
          EtotNoNoise  = EtotNoNoise+energy; 
          nCellsNoNoise++;
        }
        
        // only save if energy is larger minMip fraction
        if(energySeg > minMipFrac){ 
          aTile->SetE(energy);
          hspectraEnergyvsCellID->Fill(aTile->GetCellID(), energy);
          Etot=Etot+energy;
          nCells++;
          nCellsST= nCellsST+setup->GetLayersInSegment(aTile->GetCellID());
        } else {
          event.RemoveTile(aTile);
          j--;
        }
      } 
    } // end single tile loop
    
    hspectraEnergyTotvsNCells->Fill(nCells,Etot);
    hspectraEnergyTotvsNCellsNoNoise->Fill(nCellsNoNoise,EtotNoNoise);
    hspectraEnergyTotvsNCellsST->Fill(nCellsST,Etot);
    
    // checks for event integrity
    hSaturatedADC->Fill(satCellsADC);
    if (typeRO == ReadOut::Type::Caen){
      hSaturatedLG->Fill(satCellsADCLG);
      hNCellsLGHGCorrOutsideBound->Fill(lghgFailCells);
    } else if (typeRO == ReadOut::Type::Hgcroc) {
      hSaturatedTOT->Fill(satCellsTOT);
    }
    
    RootOutput->cd();
    if (!bREvent) TdataOut->Fill();
  }
  
  if (EventCleanup == 1){
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << rejectedEvents<< "\t/" << maxEvents  << " rejected CAEN events due to corrupted data for single channels!"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
    std::cout << "****************************************************************************************************"<< std::endl; 
  }


  std::cout << "=======================================================" << std::endl;
  std::cout << "Total events processed " << maxEvents << std::endl;
  std::cout << "Local muon triggered " << nLocalMuonTriggs << std::endl;
  std::cout << "Local noise triggered " << nLocalNoiseTriggs << std::endl;
  std::cout << "=======================================================" << std::endl;
  //*********************************************************************************************
  // Write Output tree
  //*********************************************************************************************  
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }
  
  TcalibOut->Fill();
  TcalibOut->Write();
  
  
  RootOutput->Close();
  RootInput->Close();      
  
  //*********************************************************************************************
  // Write Output hist File
  //*********************************************************************************************
  RootOutputHist->cd();

    hDeltaTime->Write();
    hspectraHGvsCellID->Write();
    hspectraHGCorrvsCellIDNoise->Write();
    hSaturatedADC->Write();
    hSaturatedADCvsCellID->Write();
    if (typeRO == ReadOut::Type::Caen){
      hspectraHGCorrvsCellID->Write();
      hspectraLGvsCellID->Write();
      hspectraLGCorrvsCellID->Write();
      hspectraLGCorrvsCellIDNoise->Write();
      hSaturatedLG->Write();
      hSaturatedLGvsCellID->Write();
      hLGHGCorrOutsideBoundCellID->Write();
      hNCellsLGHGCorrOutsideBound->Write();
    } else {
      hspectraTotvsCellID->Write();
      hspectraTotvsCellIDNoise->Write();
      hSaturatedTOT->Write();
      hSaturatedTOTCellID->Write();
      hSampleTOA->Write();
      hSampleTOAVsCellID->Write();
      hTOANsVsCellID->Write();
      hTOACorrNsVsCellID->Write();
      hspectraTOAvsCellID->Write();
      for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
        for (int h = 0; h< 2; h++){
          h2DToAvsnSample[ro][h]->Write();
          h2DWaveFormHalfAsicAll[ro][h]->Write();
          hWaveFormHalfAsicAll[ro][h]->Write();
        }
      }
    }
    hspectraEnergyvsCellID->Write();
    hspectraEnergyTotvsNCells->Write();
    hspectraEnergyTotvsNCellsST->Write();
    hspectraEnergyTotvsNCellsNoNoise->Write();
    
    TH1D* hspectraEnergyTot = (TH1D*)hspectraEnergyTotvsNCells->ProjectionY();
    hspectraEnergyTot->SetDirectory(0);
    TH1D* hspectraNCells = (TH1D*)hspectraEnergyTotvsNCells->ProjectionX();
    hspectraNCells->SetDirectory(0);
    TH1D* hspectraNCellsST = (TH1D*)hspectraEnergyTotvsNCellsST->ProjectionX();
    hspectraNCellsST->SetDirectory(0);
    hspectraEnergyTot->Write("hTotEnergy");
    hspectraNCells->Write("hNCells");
    hspectraNCellsST->Write("hNCellsST");
    
    RootOutputHist->cd("IndividualCells");
    for(ithSpectra=hSpectra.begin(); ithSpectra!=hSpectra.end(); ++ithSpectra){
      if (typeRO == ReadOut::Type::Caen)
        ithSpectra->second.FitLGHGCorr(debug,false);
      ithSpectra->second.WriteExt(true);
    }
    for(ithSpectraNotNoise=hSpectraNotNoise.begin(); ithSpectraNotNoise!=hSpectraNotNoise.end(); ++ithSpectraNotNoise){
      ithSpectraNotNoise->second.WriteExt(true);
    }
    RootOutputHist->cd("IndividualCellsNoise");
    for(ithSpectraNoise=hSpectraNoise.begin(); ithSpectraNoise!=hSpectraNoise.end(); ++ithSpectraNoise){
      ithSpectraNoise->second.WriteExt(true);
    }
    RootOutputHist->cd("IndividualCellsLocalTrigg");
    for(ithSpectraLocalTrigg=hSpectraLocalTrigg.begin(); ithSpectraLocalTrigg!=hSpectraLocalTrigg.end(); ++ithSpectraLocalTrigg){
      ithSpectraLocalTrigg->second.WriteExt(true);
    }
  RootOutputHist->Close();
  
  //**********************************************************************
  //********************* Plotting ***************************************
  //**********************************************************************
  
  TString outputDirPlots = GetPlotOutputDir();
  gSystem->Exec("mkdir -p "+outputDirPlots);
  
  //**********************************************************************
  // Create canvases for channel overview plotting
  //**********************************************************************
  Double_t textSizeRel = 0.035;
  StyleSettingsBasics("pdf");
  SetPlotStyle();
  
  TCanvas* canvas2DCorr = new TCanvas("canvasCorrPlots","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas2DCorr, 0.08, 0.13, 0.045, 0.07);
  canvas2DCorr->SetLogz(1);

  TCanvas* canvas1DSimple = new TCanvas("canvas1DSimple","",0,0,1450,1300);  // gives the page size
  DefaultCanvasSettings( canvas1DSimple, 0.08, 0.03, 0.03, 0.07);

  hDeltaTime->Scale(1./evts);
  hDeltaTime->GetYaxis()->SetTitle("counts/event");
  canvas1DSimple->SetLogy();
  PlotSimple1D(canvas1DSimple, hDeltaTime, -10000, -10000, textSizeRel, Form("%s/TimeDiffToPrevEvent.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "");
  canvas1DSimple->SetLogy(0);
  
  // overview simple plots
  PlotSimple2D( canvas2DCorr, hspectraHGvsCellID, -10000, -10000, textSizeRel, Form("%s/HG.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraHGCorrvsCellIDNoise, -50, 200, -10000, textSizeRel, Form("%s/HGCorr_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, "Local Noise triggered");
  PlotSimple2D( canvas2DCorr, hspectraEnergyvsCellID, -10000, -10000, textSizeRel, Form("%s/EnergyVsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
  PlotSimple2D( canvas2DCorr, hspectraEnergyTotvsNCells, -10000, -10000, textSizeRel, Form("%s/EnergyTotalVsNCells.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);

  // saturated ADC per event
  hSaturatedADC->Scale(1./evts);
  hSaturatedADC->GetYaxis()->SetTitle("counts/event");
  PlotSimple1D(canvas1DSimple, hSaturatedADC, -10000, -10000, textSizeRel, Form("%s/SaturatedADCPerEvent.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT #Cells_{ADC sat.} #GT= %.1f", hSaturatedADC->GetMean()  ));
  hSaturatedADCvsCellID->Scale(1./evts);
  hSaturatedADCvsCellID->GetYaxis()->SetTitle("counts/event");
  PlotSimple1D(canvas1DSimple, hSaturatedADCvsCellID, -10000, -10000, textSizeRel, Form("%s/SaturatedADCPerEventvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "");
  
  if (typeRO == ReadOut::Type::Caen){
    PlotSimple2D( canvas2DCorr, hspectraHGCorrvsCellID, -10000, -10000, textSizeRel, Form("%s/HGCorr.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraHGCorrvsCellID, 300, -10000, textSizeRel, Form("%s/HGCorr_zoomed.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGvsCellID, -10000, -10000, textSizeRel, Form("%s/LG.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGCorrvsCellID, -10000, -10000, textSizeRel, Form("%s/LGCorr.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hspectraLGCorrvsCellID, 200, -10000, textSizeRel, Form("%s/LGCorr_zoomed.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    
    // saturated LG per event
    hSaturatedLG->Scale(1./evts);
    hSaturatedLG->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hSaturatedLG, -10000, -10000, textSizeRel, Form("%s/SaturatedLGPerEvent.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT #Cells_{LG sat.} #GT= %.1f ",hSaturatedLG->GetMean()));
    hSaturatedLGvsCellID->Scale(1./evts);
    hSaturatedLGvsCellID->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hSaturatedLGvsCellID, -10000, -10000, textSizeRel, Form("%s/SaturatedLGPerEventvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "" );
    
    // LG/HG ratio sanity checks
    hNCellsLGHGCorrOutsideBound->Scale(1./evts);
    hNCellsLGHGCorrOutsideBound->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hNCellsLGHGCorrOutsideBound, -10000, -10000, textSizeRel, Form("%s/LGHGOutSideBountPerEvent.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT #Cells_{LG/HG incorr} #GT= %.1f,%0.2f%s events > cell questionable",hNCellsLGHGCorrOutsideBound->GetMean(), hNCellsLGHGCorrOutsideBound->Integral(2,hNCellsLGHGCorrOutsideBound->GetNbinsX()+1)/hNCellsLGHGCorrOutsideBound->Integral(1,hNCellsLGHGCorrOutsideBound->GetNbinsX()+1)*100, "%" ));
    hLGHGCorrOutsideBoundCellID->Scale(1./evts);
    hLGHGCorrOutsideBoundCellID->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hLGHGCorrOutsideBoundCellID, -10000, -10000, textSizeRel, Form("%s/LGHGOutSideBountPerEventvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, "" );
    
    
  } else if (typeRO == ReadOut::Type::Hgcroc){
    PlotSimple2D( canvas2DCorr, hspectraTotvsCellID, -10000, -10000, textSizeRel, Form("%s/Tot.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    if(nLocalNoiseTriggs > 1) PlotSimple2D( canvas2DCorr, hspectraTotvsCellIDNoise, -50, 200, -10000, textSizeRel, Form("%s/Tot_Noise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true, "Local Noise triggered");
    
    PlotSimple2D( canvas2DCorr, hTOANsVsCellID, -10000, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOANsvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hTOACorrNsVsCellID, -10000, setup->GetMaxCellID()+1, textSizeRel, Form("%s/TOACorrNsvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    PlotSimple2D( canvas2DCorr, hSampleTOAVsCellID, (double)it->second.samples,setup->GetMaxCellID()+1, textSizeRel, Form("%s/SampleTOAvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    
    PlotSimple2D( canvas2DCorr, hspectraEnergyTotvsNCellsST, -10000, -10000, textSizeRel, Form("%s/EnergyTotalVsNCellsSingleTile.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);
    if(nLocalNoiseTriggs > 1) PlotSimple2D( canvas2DCorr, hspectraEnergyTotvsNCellsNoNoise, -10000, -10000, textSizeRel, Form("%s/EnergyTotalVsNCellsNoNoise.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, kFALSE, "colz", true);

    // saturated TOT per event
    hSaturatedTOT->Scale(1./evts);
    hSaturatedTOT->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hSaturatedTOT, -10000, -10000, textSizeRel, Form("%s/SaturatedLGPerEvent.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT #Cells_{TOT sat.} #GT= %.1f ",hSaturatedTOT->GetMean()));
    hSaturatedTOTCellID->Scale(1./evts);
    hSaturatedTOTCellID->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hSaturatedTOTCellID, -10000, -10000, textSizeRel, Form("%s/SaturatedTOTCellsPerEventvsCellID.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
    
    
    for (Int_t ro = 0; ro < setup->GetNMaxROUnit()+1; ro++){
      for (int h = 0; h< 2; h++){      
          PlotSimple2D( canvas2DCorr, h2DToAvsnSample[ro][h],(double)it->second.samples, -10000, textSizeRel,
                            Form("%s/ToaVsNSample_Asic_%d_Half_%d.%s", outputDirPlots.Data(), ro, h, plotSuffix.Data()), 
                            it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d",ro,h));
          h2DWaveFormHalfAsicAll[ro][h]->GetXaxis()->SetRangeUser(-25, (it->second.samples)*25);
          Plot2DWithProfile( canvas2DCorr, h2DWaveFormHalfAsicAll[ro][h], hWaveFormHalfAsicAll[ro][h], -10000, -10000, textSizeRel,
                            Form("%s/Waveform_Asic_%d_Half_%d.%s", outputDirPlots.Data(), ro, h, plotSuffix.Data()), 
                            it->second, 1, kFALSE, "colz",true, Form("Asic %d, Half %d",ro,h), -1);
      }
    }
  }

  hspectraEnergyTot->Scale(1./evts);
  hspectraEnergyTot->GetYaxis()->SetTitle("counts/event");
  PlotSimple1D(canvas1DSimple, hspectraEnergyTot, -10000, -10000, textSizeRel, Form("%s/EnergyTot.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT E_{Tot} #GT = %.1f (mip/tile eq.)",hspectraEnergyTot->GetMean() ));
  hspectraNCells->Scale(1./evts);
  hspectraNCells->GetYaxis()->SetTitle("counts/event");
  PlotSimple1D(canvas1DSimple, hspectraNCells, -10000, -10000, textSizeRel, Form("%s/NCells.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT N_{Cells} #GT = %.1f",hspectraNCells->GetMean() ));
  if (typeRO == ReadOut::Type::Hgcroc){
    PlotSimple1D(canvas1DSimple, hSampleTOA, -10000, (double)it->second.samples, textSizeRel, Form("%s/NSampleToA.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1);
    hspectraNCellsST->Scale(1./evts);
    
    hspectraNCellsST->GetYaxis()->SetTitle("counts/event");
    PlotSimple1D(canvas1DSimple, hspectraNCellsST, -10000, -10000, textSizeRel, Form("%s/NCellsSingleTiles.%s", outputDirPlots.Data(), plotSuffix.Data()), it->second, 1, Form("#LT N_{tile} #GT = %.1f",hspectraNCellsST->GetMean() ));
  }

  if (ExtPlot > 0){
    calib.PrintGlobalInfo();  
    double maxADC = 4096;
    if (typeRO == ReadOut::Type::Hgcroc)
      maxADC = 1024;
    
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    // Single layer plotting
    //+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++  
    MultiCanvas panelPlot(detConf, "Calib");
    bool init1D = panelPlot.Initialize(1);
    MultiCanvas panelPlot2D(detConf, "Calib");
    bool init2D = panelPlot2D.Initialize(2);
      
    
    panelPlot.PlotSpectra( hSpectra, 0, -100, maxADC, 1.2, 
                          Form("%s/Spectra_HG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);

    if (typeRO == ReadOut::Type::Caen) {
      if(nLocalNoiseTriggs > 1 && ExtPlot > 2) panelPlot.PlotNoiseAdvWithFits(hSpectra, hSpectraNoise, 1, -50, 100, 1.2, 
                                                              Form("%s/NoiseTrigg_HG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      if(nLocalNoiseTriggs > 1 && ExtPlot > 2) panelPlot.PlotNoiseAdvWithFits(hSpectra, hSpectraNoise, 0, -50, 100, 1.2, 
                                                              Form("%s/NoiseTrigg_LG" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      panelPlot.PlotSpectra( hSpectra, 2, -2, 100, 1.2, 
                            Form("%s/Spectra_Comb" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      if (ExtPlot > 1) panelPlot2D.PlotCorrWithFits( hSpectra, 0, -20, 800, 0., 50.,
                                    Form("%s/LGHG_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      if (ExtPlot > 1) panelPlot2D.PlotCorrWithFits( hSpectra, 2, -20, 800, 0., 50.,
                                    Form("%s/LGLGhgeq_Corr",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      
    } else if (typeRO == ReadOut::Type::Hgcroc) {
      panelPlot2D.PlotCorr2DLayer(hSpectra, 4, 0, 4096, 0, 1024.,
                                Form("%s/ADCTOT",outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, 0, -1, skipPlotLayer);
      panelPlot.PlotSpectra( hSpectra, 4, -100, 4096, 1.2,
                            Form("%s/Spectra_Tot" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      panelPlot.PlotMipWithFits( hSpectra, hSpectraLocalTrigg, 1, -20, maxADC, 1.2, 
                                  Form("%s/SpectraWithMipTrigg" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      if(nLocalNoiseTriggs > 1) panelPlot.PlotNoiseAdvWithFits(hSpectra, hSpectraNoise, 1, -20, 100, 1.2, 
                                                              Form("%s/NoiseTrigg" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      if(nLocalNoiseTriggs > 1) panelPlot.Plot3SpectraOverlay(hSpectra, hSpectraNotNoise, hSpectraNoise,
                                                              1, -20, 1024, 1.2, 
                                                              Form("%s/NotNoiseTrigg" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib, skipPlotLayer);
      panelPlot.PlotTriggerPrim( hSpectraLocalTrigg, averageScalePerTile, factorMinTrigg, factorMaxTrigg, 0, 200, 1.2,
                                Form("%s/TriggPrimitive" ,outputDirPlots.Data()), plotSuffix.Data(), it->second, &calib);
    }
  }
  return true;
} // end Calibrate()

//***********************************************************************************************
//*********************** Save Noise triggers only ***************************************************
//***********************************************************************************************
bool Analyses::SaveNoiseTriggersOnly(void){
  std::cout<<"Save noise triggers into separate file"<<std::endl;
  TcalibIn->GetEntry(0);
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  int evts=TdataIn->GetEntries();
  for(int i=0; i<evts; i++){
    TdataIn->GetEntry(i);
    if (i%5000 == 0 && i > 0 && debug > 0) std::cout << "Reading " <<  i << " / " << evts << " events" << std::endl;
    for(int j=0; j<event.GetNTiles(); j++){
      Caen* aTile=(Caen*)event.GetTile(j);
      // testing for noise trigger
      if(aTile->GetLocalTriggerBit()!= (char)2){
        event.RemoveTile(aTile);
        j--;
      }
    }
    RootOutput->cd();
    TdataOut->Fill();
  }
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }

  TcalibOut->Fill();
  TcalibOut->Write();
  RootOutput->Close();
  RootInput->Close();      
  
  return true;
}

//***********************************************************************************************
//*********************** Save Noise triggers only ***************************************************
//***********************************************************************************************
bool Analyses::SaveCalibToOutputOnly(void){
  std::cout<<"Save calib into separate file: "<< GetRootCalibOutputName().Data() <<std::endl;
  RootCalibOutput->cd();
  TcalibIn->GetEntry(0);  
  TsetupIn->CloneTree()->Write();
  
  // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = GetRootCalibOutputName();
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }

  TcalibOut->Fill();
  TcalibOut->Write();
  RootCalibOutput->Close();
  
  return true;
}

//***********************************************************************************************
//*********************** Save Noise triggers only ***************************************************
//***********************************************************************************************
bool Analyses::OverWriteSetupTree(void){
  std::cout<<"Rewrite original file to new output file with updated setup tree: "<< GetRootOutputName().Data() <<std::endl;
  RootOutput->cd();
  
  if (MapInputName.CompareTo("")== 0) {
      std::cerr << "ERROR: No mapping file has been provided, please make sure you do so! Aborting!" << std::endl;
      return false;
  }
  std::cout << "creating mapping " << std::endl;
  setup->Initialize(MapInputName.Data(),debug);
  
  RootSetupWrapper rswtmp=RootSetupWrapper(setup);
  rsw=rswtmp;
  TsetupOut->Fill();  
  TsetupOut->Write();
  
  // write Data tree to new output
  TdataIn->CloneTree()->Write();
  
  
  // check whether calib should be overwritten based on external text file
  TcalibIn->GetEntry(0);  
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = GetRootOutputName();
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }
  TcalibOut->Fill();
  TcalibOut->Write();
  
  // Also copy all hists from source file
  TIter next(RootInput->GetListOfKeys());
  TKey *key;

  while ((key = (TKey*)next())) {
    // Check if the object inherits from TH1 (covers TH1F, TH1D, TH2F, etc.)
    TClass *cl = TClass::GetClass(key->GetClassName());
    if (!cl || !cl->InheritsFrom(TH1::Class())) continue;

    // Read the histo
    TH1 *hist = (TH1*)key->ReadObj();
        
    // change its ownership
    RootOutput->cd();
    TH1 *clonedHist = (TH1*)hist->Clone(); // Clone breaks dependency on sourceFile

    //write to destination file
    clonedHist->Write();
        
    // Clean up the memory for this iteration
    delete hist;
  }

  RootOutput->Close();
  
  return true;
}

//***********************************************************************************************
//*********************** Save local muon triggers only ***************************************************
//***********************************************************************************************
bool Analyses::SaveMuonTriggersOnly(void){
  std::cout<<"Save local muon triggers into separate file"<<std::endl;
  TcalibIn->GetEntry(0);
    // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }
  // Print calib info
  calib.PrintGlobalInfo();  

  
  ReadOut::Type typeRO = ReadOut::Type::Caen;

  int evts=TdataIn->GetEntries();
  for(int i=0; i<evts; i++){
    TdataIn->GetEntry(i);
    if (i == 0){
      typeRO = event.GetROtype();
      std::cout<< "Total number of events: " << evts << std::endl;
    }    
    if (i%5000 == 0 && i > 0 && debug > 0) std::cout << "Reading " <<  i << " / " << evts << " events" << std::endl;
    for(int j=0; j<event.GetNTiles(); j++){
      if (typeRO == ReadOut::Type::Caen) {
        Caen* aTile=(Caen*)event.GetTile(j);
        // testing for muon trigger
        if(aTile->GetLocalTriggerBit()!= (char)1){
          event.RemoveTile(aTile);
          j--;
        }
      } else if (typeRO == ReadOut::Type::Hgcroc){
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        // testing for muon trigger
        if(aTile->GetLocalTriggerBit()!= (char)1){
          event.RemoveTile(aTile);
          j--;
        }
      }
    }
    RootOutput->cd();
    TdataOut->Fill();
  }
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }

  // Print calib info
  calib.PrintGlobalInfo();  

  
  
  TcalibOut->Fill();
  TcalibOut->Write();
  RootOutput->Close();
  RootInput->Close();      
  
  return true;
}

//***********************************************************************************************
//*********************** Skim HGCROC data ******************************************************
//*********** write entire event if  1 cell determined fine *************************************
//***********************************************************************************************
bool Analyses::SkimHGCROCData(void){
  std::cout<<"Skim HGCROC data from pure noise"<<std::endl;
  TcalibIn->GetEntry(0);
    // check whether calib should be overwritten based on external text file
  if (OverWriteCalib){
    calib.ReadCalibFromTextFile(ExternalCalibFile,debug);
  }

  int evts=TdataIn->GetEntries();
  if (maxEvents == -1){
    maxEvents = evts;
  } else {
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
    std::cout << "ATTENTION: YOU ARE RESETTING THE MAXIMUM NUMBER OF EVENTS TO BE PROCESSED TO: " << maxEvents << ". THIS SHOULD ONLY BE USED FOR TESTING!" << std::endl;
    std::cout << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!" << std::endl;
  }

  long evtTrigg = 0;
  
  for(int i=0; i<evts && i < maxEvents; i++){
    TdataIn->GetEntry(i);
    if (i%5000 == 0 && i > 0 && debug > 0) std::cout << "Reading " <<  i << " / " << evts << " events" << std::endl;
    bool triggered = false;
    // Decide for the entire event before removing any tiles. A trigger on
    // a later tile must also retain the untriggered tiles preceding it.
    for(int j=0; j<event.GetNTiles(); j++){
      Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
      // testing for any signal beyond noise
      if (debug > 3){
        aTile->PrintWaveFormDebugInfo(calib.GetPedestalMeanH(aTile->GetCellID()), calib.GetPedestalMeanL(aTile->GetCellID()), calib.GetPedestalSigL(aTile->GetCellID()));
      }
      
      if (aTile->GetRawTOA() > 0) triggered= true;
      if (aTile->GetLocalTriggerBit()== (char)1) triggered= true;
    }
  
    if (!triggered && debug == 3){
      for(int j=0; j<event.GetNTiles(); j++){
        Hgcroc* aTile=(Hgcroc*)event.GetTile(j);
        // testing for any signal beyond noise
        aTile->PrintWaveFormDebugInfo(calib.GetPedestalMeanH(aTile->GetCellID()), calib.GetPedestalMeanL(aTile->GetCellID()), calib.GetPedestalSigL(aTile->GetCellID()));
      }
    }

    if (!triggered){
      // Remove only rejected events' tiles, after completing the scan.
      for (int j=event.GetNTiles()-1; j>=0; --j){
        event.RemoveTile(event.GetTile(j));
      }
    }
    
    RootOutput->cd();
    if (event.GetNTiles() > 0){
      evtTrigg++;
      TdataOut->Fill();
    }
  }
  TdataOut->Write();
  TsetupIn->CloneTree()->Write();
  
  std::cout << "Evts in: " << maxEvents << "\t skimmed: " << evtTrigg << std::endl;
  
  if (IsCalibSaveToFile()){
    TString fileCalibPrint = RootOutputName;
    fileCalibPrint         = fileCalibPrint.ReplaceAll(".root","_calib.txt");
    calib.PrintCalibToFile(fileCalibPrint);
  }

  TcalibOut->Fill();
  TcalibOut->Write();
  RootOutput->Close();
  RootInput->Close();      
  
  return true;
}

//***********************************************************************************************
//*********************** Create output files ***************************************************
//***********************************************************************************************
bool Analyses::CreateOutputRootFile(void){
  if(Overwrite){
    std::cout << "overwriting exisiting output file" << std::endl;
    RootOutput=new TFile(RootOutputName.Data(),"RECREATE");
  } else{
    std::cout << "creating output file" << std::endl;
    RootOutput = new TFile(RootOutputName.Data(),"CREATE");
  }
  if(RootOutput->IsZombie()){
    std::cout<<"Error opening '"<<RootOutput<<"'no reachable path? Exist without force mode to overwrite?..."<<std::endl;
    return false;
  }
  return true;
}

//***********************************************************************************************
//*********************** Create output files ***************************************************
//***********************************************************************************************
bool Analyses::CreateOutputRootHistFile(void){
  std::cout << "Additional Output with histos being created: " << RootOutputNameHist.Data() << std::endl;
  if(Overwrite){
    std::cout << "overwriting exisiting output file" << std::endl;
    RootOutputHist=new TFile(RootOutputNameHist.Data(),"RECREATE");
  } else{
    std::cout << "creating output file" << std::endl;
    RootOutputHist = new TFile(RootOutputNameHist.Data(),"CREATE");
  }
  if(RootOutputHist->IsZombie()){
    std::cout<<"Error opening '"<<RootOutputHist<<"'no reachable path? Exist without force mode to overwrite?..."<<std::endl;
    return false;
  }
  return true;
}

//***********************************************************************************************
//*********************** Read external bad channel map *****************************************
//***********************************************************************************************
std::map<int,short> Analyses::ReadExternalBadChannelMap(void){
  
  std::cout << "Reading in external mapping file" << std::endl;
  std::map<int,short> bcmap;
  
  std::ifstream bcmapFile;
  bcmapFile.open(ExternalBadChannelMap,std::ios_base::in);
  if (!bcmapFile) {
    std::cout << "ERROR: file " << ExternalBadChannelMap.Data() << " not found!" << std::endl;
    return bcmap;
  }

  for( TString tempLine; tempLine.ReadLine(bcmapFile, kTRUE); ) {
    // check if line should be considered
    if (tempLine.BeginsWith("%") || tempLine.BeginsWith("#")){
      continue;
    }
    if (debug > 1) std::cout << tempLine.Data() << std::endl;

    // Separate the string according to tabulators
    TObjArray *tempArr  = tempLine.Tokenize(" ");
    if(tempArr->GetEntries()<2){
      if (debug > 1) std::cout << "nothing to be done" << std::endl;
      delete tempArr;
      continue;
    } 
    
    int mod     = ((TString)((TObjString*)tempArr->At(0))->GetString()).Atoi();
    int layer   = ((TString)((TObjString*)tempArr->At(1))->GetString()).Atoi();
    int row     = ((TString)((TObjString*)tempArr->At(2))->GetString()).Atoi();
    int col     = ((TString)((TObjString*)tempArr->At(3))->GetString()).Atoi();
    short bc    = short(((TString)((TObjString*)tempArr->At(4))->GetString()).Atoi());
    
    int cellID  = setup->GetCellID( row, col, layer, mod);    
                
    if (debug > 1) std::cout << "cellID " << cellID << "\t BC status: " << bc<< std::endl;
    bcmap[cellID]=bc;
  }
  std::cout << "registered " << bcmap.size() << " bad channels!" << std::endl;
  return bcmap;  
  
}
