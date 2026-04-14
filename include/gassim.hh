#include <cstdlib>
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <random>

#include <TApplication.h>
#include <TCanvas.h>
#include <TH1F.h>
#include <TLine.h>
#include <TMarker.h>
#include <TLegend.h>

#include "Garfield/ComponentComsol.hh"
#include "Garfield/ViewField.hh"
#include "Garfield/ViewFEMesh.hh"
#include "Garfield/MediumMagboltz.hh"
#include "Garfield/Sensor.hh"
#include "Garfield/AvalancheMicroscopic.hh"
#include "Garfield/AvalancheMC.hh"
#include "Garfield/Random.hh"

std::ofstream trackfile;
float h,lx=0.25,ly=0.25,lz; 
std::random_device rd;  // 用于获得种子
std::mt19937 gen(rd()); // 标准的随机数生成器
std::uniform_real_distribution<> distrib(0.0, 1.0);
std::uniform_real_distribution<> distrib_1(0.0, 0.5);
std::uniform_real_distribution<> distrib_2(0.0, 0.5);
std::uniform_real_distribution<> distrib_3(0.02, 3.62);
void handle_1(double x, double y, double z, double t,int type, int level, Garfield::Medium* m,double e0, double e1, double dx0,double dy0, double dz0, double dx1,double dy1, double dz1)
{
  if( distrib(gen) < 3e-5 )
  {
    trackfile  << x <<" "<< y <<" "<< z <<" "<< t << " "<< type << std::endl;
  }

  if ( z > h - 0.1 )
  {
    lx = x; ly = y;
  }
  return;
}

void handle_2(double x, double y, double z, double t,int type, int level, Garfield::Medium* m,double e0, double e1, double dx0,double dy0, double dz0, double dx1,double dy1, double dz1)
{
  if( (type == 4 or type == 1) and z > h )
  {
    trackfile  << x <<" "<< y <<" "<< z <<" "<< t << " "<< type << std::endl;
  }
  return;
}

class gassim
{
    private:
        double height,pressure,temperature;
        double pitch = 0.5;
        Garfield::ComponentComsol* fm_1, *fm_2;
        Garfield::MediumMagboltz *GXe, *LXe;
        Garfield::Sensor* sensor_1,* sensor_2;
        Garfield::AvalancheMicroscopic* aval_1, * aval_2;
        Garfield::AvalancheMC* drift;
    public:
        void LXerun(double x, double y, double z);
        void GXerun();
        gassim(int H, float P, float T);
        ~gassim();
};

gassim::gassim(int H, float P, float T)
{
  this->fm_1 =  new Garfield::ComponentComsol;
  this->fm_2 =  new Garfield::ComponentComsol;
  this->sensor_1 = new Garfield::Sensor;
  this->sensor_2 = new Garfield::Sensor;
  this->aval_1 = new Garfield::AvalancheMicroscopic;
  this->aval_2 = new Garfield::AvalancheMicroscopic;
  this->drift = new Garfield::AvalancheMC;
  this->GXe = new  Garfield::MediumMagboltz;
  this->LXe = new  Garfield::MediumMagboltz;
  this->height = H;
  this->pressure = P;
  this->temperature = T;
  constexpr double pitch =  0.5;           // width of the web [cm]
  fm_1->Initialise("input/mesh/mesh_hL_"+std::to_string(int(height))+".mphtxt", "input/dielectrics_l.dat", "input/field/field_hL_"+std::to_string(int(height))+".txt" , "mm");
  fm_1->EnableMirrorPeriodicityX();
  fm_1->EnableMirrorPeriodicityY();  
  fm_1->PrintRange();
  // Garfield::ViewField *fieldView;           
  // fieldView->SetComponent(fm_1);
  // fieldView->SetPlane(0, -1, 0, 0, 0, 0);
  // fieldView->SetArea(-5 * pitch, -1 , 5 * pitch, 4.12);


  LXe->SetComposition("xe",100);
  LXe->LoadGasFile("input/LXe.gas");
  LXe->SetTemperature(293.);
  LXe->SetPressure(1350.);
  LXe->Initialise(true);
  fm_1->SetMedium(0,LXe);
  sensor_1->AddComponent(fm_1);
  sensor_1->SetArea(-5 * pitch, -5 * pitch, 0 , 5 * pitch,  5 * pitch, 6.); //The computation region
  aval_1->EnableExcitationMarkers(true);
  aval_1->SetSensor(sensor_1);
  aval_1->SetUserHandleCollision(handle_1);

  GXe->SetComposition("xe", 100.);
  GXe->SetTemperature(temperature);
  GXe->SetPressure(760.* pressure); //from Databsase
  GXe->Initialise(true);
  GXe->LoadIonMobility("/home/xlf/frameworks/garfieldpp/install/share/Garfield/Data/IonMobility_Xe+_P32_Xe.txt");
  fm_2->Initialise("input/mesh/mesh_hL_"+std::to_string(int(height))+".mphtxt", "input/dielectrics_g.dat", "input/field/field_hL_"+std::to_string(int(height))+".txt" , "mm");
  fm_2->EnableMirrorPeriodicityX();
  fm_2->EnableMirrorPeriodicityY();  
  fm_2->SetMedium(0,GXe);
  sensor_2->AddComponent(fm_2);
  sensor_2->SetArea(-8 * pitch, -8 * pitch, 0 , 8 * pitch,  8 * pitch, 6.); //The computation region
  aval_2->EnableExcitationMarkers(true);
  aval_2->SetSensor(sensor_2);
  aval_2->SetUserHandleCollision(handle_2);
}


void gassim::LXerun(double x, double y, double z)
{
  aval_1->AvalancheElectron(x,y,z, 0., 1 , 0., 0., 0.);
}

void gassim::GXerun()
{
  aval_2->SetTimeWindow(0.,1600.);
  aval_2->AvalancheElectron(lx, ly, 3.6 + 0.04 + this->height/100 + 1e-3, 0., 1 , 0., 0., 0.);
  int ne = 0, ni = 0;
  aval_2->GetAvalancheSize(ne, ni);
  unsigned int nEl = 0;
  unsigned int nIon = 0;
  unsigned int nAtt = 0;
  unsigned int nInel = 0;
  unsigned int nExc = 0;
  unsigned int nSup = 0;
  GXe -> GetNumberOfElectronCollisions(nEl, nIon, nAtt, nInel, nExc, nSup);
  std::cout << ne << ", " <<ni << std::endl;

   std::cout << nIon << "  Number of excitations: " << nExc << "\n";
}