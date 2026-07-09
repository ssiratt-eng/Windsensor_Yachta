// NMEA telegrams
// sendmode 0 = no serial, 1 = serial active

String sendMWV(int sendmode){
  
  String HexCheckSum;
  String NMEAWindSpeed;
  String SendWindSpeed;
  
  // Create NMEA string for wind speed $WIMWV,x.x,a,x.x,a,A*hh<CR><LF>
  NMEAWindSpeed = "WIMWV," + String(winddirection, 1);
  if(strcmp(actconf.windType, "R") == 0){
    NMEAWindSpeed +=  ",R,"; 
  }
  else{
    NMEAWindSpeed +=  ",T,";
  } 
  if(strcmp(actconf.speedUnit, "kn") == 0){
    NMEAWindSpeed +=  String(windspeed_kn, 1);
    NMEAWindSpeed +=  ",N,A";
  }  
  if(strcmp(actconf.speedUnit, "m/s") == 0){
    NMEAWindSpeed +=  String(windspeed_mps, 1);
    NMEAWindSpeed +=  ",M,A";
  }
  if(strcmp(actconf.speedUnit, "km/h") == 0){
    NMEAWindSpeed +=  String(windspeed_kph, 1);
    NMEAWindSpeed +=  ",K,A";
  }        
  // Build CheckSum
  HexCheckSum = String(CheckSum(NMEAWindSpeed), HEX);
  // Build complete NMEA string
  SendWindSpeed = "$" + NMEAWindSpeed;
  SendWindSpeed += "*";
  SendWindSpeed += HexCheckSum;
  if((int(actconf.serverMode) == 1 && sendmode == 1) || (int(actconf.serverMode) == 4 && sendmode == 1) || (int(actconf.debug) >= 3 && sendmode == 1)){
    Serial.println(SendWindSpeed);
  }

  return SendWindSpeed;
}

String sendVWR(int sendmode){
  
  String HexCheckSum;
  String NMEAWindSpeed;
  String SendWindSpeed;
    
  // Create NMEA string for wind speed $WIVWR,x.x,a,x.x,N,x.x,M,x.x,K*hh<CR><LF>    
  NMEAWindSpeed = "WIVWR," + String(winddirection2, 1);
  if(winddirection >= 0 && winddirection < 180){
    NMEAWindSpeed += ",R,";
  }
  else{
    NMEAWindSpeed += ",L,";
  }
  NMEAWindSpeed += String(windspeed_kn, 1);
  NMEAWindSpeed += ",N,";
  NMEAWindSpeed += String(windspeed_mps, 1);
  NMEAWindSpeed += ",M,";
  NMEAWindSpeed += String(windspeed_kph, 1);
  NMEAWindSpeed += ",K";
  // Build CheckSum
  HexCheckSum = String(CheckSum(NMEAWindSpeed), HEX);
  // Build complete NMEA string
  SendWindSpeed = "$" + NMEAWindSpeed;
  SendWindSpeed += "*";
  SendWindSpeed += HexCheckSum;
  if((int(actconf.serverMode) == 1 && sendmode == 1) || (int(actconf.debug) >= 3 && sendmode == 1)){
    Serial.println(SendWindSpeed);
  }

  return SendWindSpeed;
}
  
String sendVPW(int sendmode){
  
  String HexCheckSum;
  String NMEAWindSpeed;
  String SendWindSpeed;

   if (winddirection >= (180 - float(actconf.downWindRange)) && winddirection <= (180 + float(actconf.downWindRange))){
    downwindspeed_kn = windspeed_kn;
    downwindspeed_mps = windspeed_mps;
   }
   else{
    downwindspeed_kn = 0;
    downwindspeed_mps = 0;
   }

  // Create NMEA string for wind speed $WIVPW,x.x,N,x.x,M*hh<CR><LF>    
  NMEAWindSpeed = "WIVPW," + String(downwindspeed_kn, 1);
  NMEAWindSpeed += ",N,";
  NMEAWindSpeed += String(downwindspeed_mps, 1);
  NMEAWindSpeed += ",M";
  // Build CheckSum
  HexCheckSum = String(CheckSum(NMEAWindSpeed), HEX);
  // Build complete NMEA string
  SendWindSpeed = "$" + NMEAWindSpeed;
  SendWindSpeed += "*";
  SendWindSpeed += HexCheckSum;
  if((int(actconf.serverMode) == 1 && sendmode == 1) || (int(actconf.debug) >= 3 && sendmode == 1)){
    Serial.println(SendWindSpeed);
  }

  return SendWindSpeed;
}
  
String sendINF(int sendmode){
  
  String HexCheckSum;
  String NMEAWindSpeed;
  String SendWindSpeed;
  
  // Create NMEA string for wind speed $PWINF,0,x.x,D,x.x,D,x.x,M,x.x,K,x.x,N,x.x,B,A*hh<CR><LF>
  NMEAWindSpeed = "PWINF," + String(actconf.sensorID);
  NMEAWindSpeed +=  ",";
  NMEAWindSpeed +=  String(winddirection, 1);
  NMEAWindSpeed +=  ",D,";
  NMEAWindSpeed +=  String(dirresolution);
  NMEAWindSpeed +=  ",D,";
  NMEAWindSpeed +=  String(windspeed_mps, 1);
  NMEAWindSpeed +=  ",M,";
  NMEAWindSpeed +=  String(windspeed_kph, 1);
  NMEAWindSpeed +=  ",K,";
  NMEAWindSpeed +=  String(windspeed_kn, 1);
  NMEAWindSpeed +=  ",N,";
  NMEAWindSpeed +=  String(windspeed_bft);
  NMEAWindSpeed +=  ",B,";
  // Build CheckSum
  HexCheckSum = String(CheckSum(NMEAWindSpeed), HEX);
  // Build complete NMEA string
  SendWindSpeed = "$" + NMEAWindSpeed;
  SendWindSpeed += "*";
  SendWindSpeed += HexCheckSum;
  if((int(actconf.serverMode) == 1 && sendmode == 1) || (int(actconf.debug) >= 3 && sendmode == 1)){
    Serial.println(SendWindSpeed);
  }

  return SendWindSpeed;
}
  
// Send temperature data from DS18B20
String sendWST(int sendmode){
  
  String HexCheckSum;
  String NMEASensorTemp;
  String SendSensorTemp;
  
  // Create NMEA string for wind sensor temperature $PWWST,C,0,x.x,A*hh<CR><LF>
  if(strcmp(actconf.tempUnit, "C") == 0){
    NMEASensorTemp = "PWWST,C," + String(actconf.sensorID);
    NMEASensorTemp += ",";
    NMEASensorTemp += String(temperature, 1);
  }
  else{
    NMEASensorTemp = "PWWST,F," + String(actconf.sensorID);
    NMEASensorTemp += ",";
    NMEASensorTemp += String(temperature, 1);
  }
  NMEASensorTemp += ",A";
  // Build CheckSum
  HexCheckSum = String(CheckSum(NMEASensorTemp), HEX);
  // Build complete NMEA string
  SendSensorTemp = "$" + NMEASensorTemp;
  SendSensorTemp += "*";
  SendSensorTemp += HexCheckSum;
  if((int(actconf.serverMode) == 1 && sendmode == 1) || (int(actconf.debug) >= 3 && sendmode == 1)){
    Serial.println(SendSensorTemp);
  }
  
  return SendSensorTemp;
}

// Send environment data from BME280
String sendWSE(int sendmode){
  
  String HexCheckSum;
  String NMEAWSE;
  String SendWSE;
  
  // Create NMEA string for wind speed $PWWSE,0,x.x,C,x.x,B,x.x,P,x.x,C,x.x,M,A*hh<CR><LF>
  NMEAWSE = "PWWSE," + String(actconf.sensorID);
  NMEAWSE +=  ",";
  NMEAWSE +=  String(airtemperature, 1);
  if(strcmp(actconf.tempUnit, "C") == 0){
    NMEAWSE +=  ",C,";
  }
  else{
    NMEAWSE +=  ",K,";
  }
  NMEAWSE +=  String(airpressure, 1);
  NMEAWSE +=  ",B,";
  NMEAWSE +=  String(airhumidity, 1);
  NMEAWSE +=  ",P,";
  NMEAWSE +=  String(dewpoint, 1);
  if(strcmp(actconf.tempUnit, "C") == 0){
    NMEAWSE +=  ",C,";
  }
  else{
    NMEAWSE +=  ",K,";
  }
  NMEAWSE +=  String(altitude, 1);
  NMEAWSE +=  ",M,";
  // Build CheckSum
  HexCheckSum = String(CheckSum(NMEAWSE), HEX);
  // Build complete NMEA string
  SendWSE = "$" + NMEAWSE;
  SendWSE += "*";
  SendWSE += HexCheckSum;
  if((int(actconf.serverMode) == 1 && sendmode == 1) || (int(actconf.debug) >= 3 && sendmode == 1)){
    Serial.println(SendWSE);
  }

  return SendWSE;
}
