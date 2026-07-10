// Calculations of wind speed and wind direction
// Data are defined as global data

// Round float to int
int roundFloat2Int(float x)
{
  if(x>0) return (int)(x + 0.5);
  return (int)(x - 0.5);
}

// Convert °C to °F
float convertCtoF(float value){
 float fahrenheit = (value * 9 / 5) + 32;
 return fahrenheit;
}

// Dewpoint calculation
// Refer: https://de.wikipedia.org/wiki/Taupunkt
float dewp(float temp, float humidity) {
//  float K1 = 6.112;   // [hPa]
  float K2 = 17.62;   // [1]
  float K3 = 243.12;  // [°C]
  float term1 = (K2 * temp) / (K3 + temp);
  float term2 = (K2 * K3) / (K3 + temp);
  float term3 = log(humidity / 100);                  // Humidiy range 0...1
  float dewp = K3 *((term1 + term3)/(term2 - term3));
  return dewp;
}

void calculationData(){
  // Snapshot the shared timer/ISR values into locals. This is the ONLY part
  // that needs to be atomic. Everything below (I2C, OneWire, WiFi, math) runs
  // with interrupts ENABLED so those buses and the WiFi stack are not starved.
  float time1_avg, time2_avg, time1;
  ATOMIC(){
    time1_avg = ::time1_avg;   // globals written by buildaverage()/counter ISR
    time2_avg = ::time2_avg;
    time1     = ::time1;
  }

    // Is connected with extern WLAN network
    if(WiFi.localIP().toString() != "0.0.0.0"){
      fieldstrength = float(WiFi.RSSI());
      if(fieldstrength > 0){
        fieldstrength = -100.0;
      }
      quality = 100  - (((fieldstrength * -1) - 50) * 2);
      if(quality < 0){
        quality = 0;
      }
      if(quality > 100){
        quality = 100;
      }
    }
    else{
      fieldstrength = 0;
      quality = 0;
    }

    // Read device temperature 1Wire DS18B20 (non-blocking / asynchronous).
    // In blocking mode requestTemperatures() waits ~750 ms for a 12-bit
    // conversion; doing that every cycle stalls the whole system and can trip
    // the watchdog. Instead we read the PREVIOUS conversion and immediately
    // kick off the next one (setWaitForConversion(false) is set in setup()),
    // no more often than tempInterval.
    // NOTE: the -6.0 self-heating compensation was tuned for the old ~2 Hz
    // polling. With this slower cadence the sensor self-heats far less, so
    // re-check and likely reduce this offset after bench testing.
    if(strcmp(actconf.tempSensorType, "DS18B20") == 0){
      static unsigned long lastTempRead = 0;
      const unsigned long tempInterval = 3000;   // [ms] temperature update period
      if(millis() - lastTempRead >= tempInterval){
        float rawC = DS18B20.getTempCByIndex(0);
        if(rawC <= DEVICE_DISCONNECTED_C){        // -127 => sensor not responding
          tempSensorStatus = 0;                   // FAULT (keep the last good value)
        }
        else{
          tempSensorStatus = 1;                   // OK
          if(strcmp(actconf.tempUnit, "C") == 0){
            temperature = rawC - actconf.caltemp;                        // Temperature offset (set on the Settings page)
          }
          else{
            temperature = (rawC - actconf.caltemp) * 9.0 / 5.0 + 32.0;   // Temperature offset (set on the Settings page)
          }
        }
        DS18B20.requestTemperatures();   // start next conversion, returns immediately
        lastTempRead = millis();
      }
    }

    // time1 = time in [ms] for one rotation
    // time2 = time in [ms] between wind speed sensor and wind direction sensor
    if(time1_avg == 0){
      time1_avg = 0.1;
    }

    // Calculate wind direction for WiFi1000 wind sensor
    if(strcmp(actconf.windSensorType, "WiFi 1000") == 0){
      // Calculate only wind direction when time values ok
      if(time1_avg < 1000 && time2_avg < 1000){
        // Raw wind direction 0...360°, dir[°] = time2[ms] / time1[ms] *360
        rawwinddirection = time2_avg / time1_avg * 360;
      }
      magnitude = 0; // Set values for AS5600
      magsensor = 0;
      windDirSensorOK = 1;   // WiFi 1000 uses no I2C direction sensor
    }

    // Calculate wind direction for Yachta, Jukolein and Ventus wind sensor
    if(strcmp(actconf.windSensorType, "Yachta") == 0 || strcmp(actconf.windSensorType, "Jukolein") == 0){
      // Runtime health check: re-probe the AS5600 on I2C. i2creadyAS5600 was only
      // set at boot, but a masthead sensor can drop out later (moisture, corroded
      // connector), so we must detect that instead of reading stale garbage.
      Wire.beginTransmission(i2cAddressAS5600);
      i2creadyAS5600 = (Wire.endTransmission() == 0) ? 1 : 0;
      if(i2creadyAS5600 == 1){
        magnitude = ams5600.getMagnitude();
        magsensor = ams5600.getRawAngle() * 0.087; // 0...4096 which is 0.087 of a degree
        windDirSensorOK = (ams5600.detectMagnet() == 1) ? 1 : 0;  // magnet present?
        // Limiting values outer range
        if(magsensor < 0){
          magsensor = 0;
        }
        if(magsensor > 360){
          magsensor = 360;
        }
      }
      else{
        magnitude = 0;
        magsensor = 0;
        windDirSensorOK = 0;                        // I2C not responding => fault
      }
      rawwinddirection = magsensor;
    }

    // Calculate wind direction for Yachta 2.0 (Attention! Inverse rotation because the MT6701 measure counter clock)
    if(strcmp(actconf.windSensorType, "Yachta 2.0") == 0){
      // Runtime health check: re-probe the MT6701 on I2C (see AS5600 note above)
      Wire.beginTransmission(i2cAddressMT6701);
      i2creadyMT6701 = (Wire.endTransmission() == 0) ? 1 : 0;
      if(i2creadyMT6701 == 1){
        magnitude = 0;                              // 0...16384 which is 0.0219 of a degree
        magsensor = 360 - mt6701.getDegreesAngle(); // value in degree
        windDirSensorOK = 1;
        // Limiting values outer range
        if(magsensor < 0){
          magsensor = 0;
        }
        if(magsensor > 360){
          magsensor = 360;
        }
      }
      else{
        magnitude = 0;
        magsensor = 0;
        windDirSensorOK = 0;                        // I2C not responding => fault
      }
      rawwinddirection = magsensor;
    }

    // Calculate wind direction for Ventus wind sensor (Attention! Inverse rotation because the AS5600 measure on bottom side)
    if(strcmp(actconf.windSensorType, "Ventus") == 0){
      // Runtime health check: re-probe the AS5600 on I2C (see note above)
      Wire.beginTransmission(i2cAddressAS5600);
      i2creadyAS5600 = (Wire.endTransmission() == 0) ? 1 : 0;
      if(i2creadyAS5600 == 1){
        magnitude = ams5600.getMagnitude();
        magsensor = 360 - ams5600.getRawAngle() * 0.087; // 0...4096 which is 0.087 of a degree
        windDirSensorOK = (ams5600.detectMagnet() == 1) ? 1 : 0;  // magnet present?
        // Limiting values outer range
        if(magsensor < 0){
          magsensor = 0;
        }
        if(magsensor > 360){
          magsensor = 360;
        }
      }
      else{
        magnitude = 0;
        magsensor = 0;
        windDirSensorOK = 0;                        // I2C not responding => fault
      }
      rawwinddirection = magsensor;

      if(i2creadyBME280 == 1 && strcmp(actconf.tempSensorType, "BME280") == 0){
        tempSensorStatus = 1;                       // BME280 responding => OK
        if(strcmp(actconf.tempUnit, "C") == 0){
          airtemperature = bme.readTemperature();
        }
        else{
          airtemperature = convertCtoF(bme.readTemperature());
        }
        airpressure = bme.readPressure() / 100;
        airhumidity = bme.readHumidity();
        dewpoint = dewp(airtemperature, airhumidity);
        altitude = bme.readAltitude(SEALEVELPRESSURE_HPA);
      }
      else{
        if(strcmp(actconf.tempSensorType, "BME280") == 0){
          tempSensorStatus = 0;                     // BME280 configured but not responding => fault
        }
        airtemperature = 0;
        airpressure = 0;
        airhumidity = 0;
        dewpoint = 0;
        altitude = 0;
      }
      rawwinddirection = magsensor;
      
    }
    
    // Wind direction with offset
    if((rawwinddirection + actconf.offset) >= 0 && (rawwinddirection + actconf.offset) <= 360){
      winddirection = rawwinddirection + actconf.offset;
    }
    if((rawwinddirection + actconf.offset) > 360){
      winddirection = rawwinddirection + actconf.offset - 360;
    }
    if((rawwinddirection + actconf.offset) < 0){
      winddirection = 360 - (abs(actconf.offset) - rawwinddirection);
    }
    
    // Limiting max deviations between two measuring values of wind direction
    if(abs(winddirection - winddirection_old) > maxwinddirdev && winddirection > maxwinddirdev && winddirection < 360 -maxwinddirdev){
      if(winddirection - winddirection_old > 0){
        winddirection = winddirection_old + maxwinddirdev;
      }
      else{
        winddirection = winddirection_old - maxwinddirdev;
      }
    }
    winddirection_old = winddirection;
    
    // Wind direction 0...180° for each boat side
    if(winddirection >= 0 && winddirection <= 180){
      winddirection2 = winddirection;
    }
    else{
      winddirection2 = 360 - winddirection;
    }
    // Calculate wind direction resolution for NoRa1000 wind sensor
    if(strcmp(actconf.windSensorType, "WiFi 1000") == 0){
      // Wind direction resolution res[°] = 360 / time1
      dirresolution = 360 / (time1 * 10);  // now 100us counter
      if(dirresolution > 20.0){
        dirresolution = 0.0;
      }
    }
    // Calculate wind direction resolution for Yachta and Jukolein wind sensor
    if(strcmp(actconf.windSensorType, "Yachta") == 0 || strcmp(actconf.windSensorType, "Jukolein") == 0 || strcmp(actconf.windSensorType, "Ventus") == 0){
      dirresolution = 0.087;
    }
    // Calculate wind direction resolution for Yachta 2.0 wind sensor
    if(strcmp(actconf.windSensorType, "Yachta 2.0") == 0){
      dirresolution = 0.0219;
    }
    // Calculate only wind speed when time values ok
    if(time1_avg < 1000 && time2_avg < 1000){
      if(strcmp(actconf.windSensorType, "WiFi 1000") == 0 || strcmp(actconf.windSensorType, "Ventus") == 0){
        // Wind speed n[Hz] = 1 / time1[ms] *1000  // 1 pulse per round
        windspeed_hz = 1.0 / time1_avg * 1000;
      }
      if(strcmp(actconf.windSensorType, "Yachta") == 0 || strcmp(actconf.windSensorType, "Yachta 2.0") == 0 || strcmp(actconf.windSensorType, "Jukolein") == 0){
        // Wind speed n[Hz] = 1 / time1[ms] *1000 / 2
        windspeed_hz = 1.0 / time1_avg * 1000 / 2; // 2 pulses per round
      }
    }

    // Eleminate the big start value direct after wind sensor start
    if(windspeed_hz > 100){
      windspeed_hz = 0;
    }

    // If zero wind speed the set wind speed to 0 Hz
    // Controlled via Timer4 routine
    if(flag3 == true){
       windspeed_hz = 0.0;
    }

    if(strcmp(actconf.windSensorType, "WiFi 1000") == 0){
      // Wind speed, v[m/s] = (2 * Pi * n[Hz] * r[m]) / lamda[1]
      windspeed_mps = (2 * pi * windspeed_hz * radius) / lamda;
    }
    if(strcmp(actconf.windSensorType, "Yachta") == 0 || strcmp(actconf.windSensorType, "Yachta 2.0") == 0 || strcmp(actconf.windSensorType, "Jukolein") == 0){
      // Wind speed, v[m/s] = (2 * Pi * n[Hz] * r[m]) / lamda[1]
      windspeed_mps = (2 * pi * windspeed_hz * radius2) / lamda;
    }
    if(strcmp(actconf.windSensorType, "Ventus") == 0){
      // Wind speed, v[m/s] = (2 * Pi * n[Hz] * r[m]) / lamda[1]
      windspeed_mps = (2 * pi * windspeed_hz * radius3) / lamda;
    }
    
    // Calibration of wind speed data
    windspeed_mps = windspeed_mps * actconf.calslope + actconf.caloffset;
    if(windspeed_mps < 0){
      windspeed_mps = 0;
    }

    // Wind speed, v[km/h] = v[m/s] * 3.6
    windspeed_kph = windspeed_mps * 3.6;
    // Wind speed, v[kn] = v[m/s] * 1.94384
    windspeed_kn = windspeed_mps * 1.94384;
    term3 = 0.0000222 * windspeed_kn;
    term3 *= windspeed_kn;
    term3 *= windspeed_kn;
    term2 = 0.0034132 * windspeed_kn;
    term2 *= windspeed_kn;
    term1 = 0.2981666 * windspeed_kn;
    // Wind speed v[bft] = 0.0000222 * v³[kn] - 0.0034132 * v²[kn] + 0.2981666 * v[kn] + 0.1467082
    windspeed_bft = roundFloat2Int(term3 - term2 + term1 + 0.1467082);
    // Limiting wind speed for bft lower than 12
    if(windspeed_bft > 12){
     windspeed_bft = 12;
    }
}

void simulationData(){
  // Atomic Block (not interruptible)
  ATOMIC(){
    int i = 0;
    int speedmps;         // Actual calculated speed in [m/s]
    int winddir;          // Actual calculated wind direction in [°]
    int steps = 600;      // Number of steps for one pointer round
                          // Time for oune round is steps * 500ms
    
    fieldstrength = -100;    // No signal
     quality = 100  - (((fieldstrength * -1) - 50) * 2);
      
     if(strcmp(actconf.tempUnit, "C") == 0){
      //Basis unit is °C
      temperature = float(random(210, 220)) / 10;
     }
     else{
      temperature = float(random(210, 220)) / 10;
      //(0 °C × 9/5) + 32 = 32 °F
      temperature = (temperature * 9 / 5) + 32;
     }
     sensor1 =  int(random(0, 2));
     sensor2 =  int(random(0, 2));

     magnitude = int(random(300, 450));
     magsensor = int(random(0, 360));

     airtemperature = float(random(210, 230)) / 10;
     airpressure = float(random(9000, 10100)) / 10;
     airhumidity = float(random(700, 800)) / 10;
     dewpoint = float(random(10, 150)) / 10;
     altitude = float(random(500, 560)) / 10;
     
//**************************************************************************

    // Calculate demo data in timearrays with random numbers for DEMO mode
    randomSeed(micros());
    for (i = 0; i < average; i++){
     // Calculate demo data for wind speed
     speedmps = ((demoSet % steps) * 38 / steps) + 1;
     // Add 40% noise
     speedmps += speedmps * 0.4 * float(random(0, 10)) / 10;
     // t1[ms] = (2 * Pi * 1000 * radius[m]) / (speed[m/s] * lamda)
     time1 = (2 * pi * 1000 * radius) / (speedmps * lamda);
     timearray1[i] = time1;
     // Calculate demo data for wind direction
     winddir = ((demoSet % steps) * 360 / steps);
     // Add 40% noise
     winddir += winddir * 0.4 * float(random(0, 10)) / 10;
     // t2[ms] = (t1 * winddir[°]) / 360°
     time2 = (timearray1[i] * winddir) / 360;
     timearray2[i] = time2;
    }
    demoSet ++;
    /*
    Serial.print("Ratio: ");
    Serial.print((timearray2[0]/timearray1[0]));
    Serial.print("   1: " );
    Serial.print(timearray1[0]);
    Serial.print("   2: " );
    Serial.println(timearray2[0]);
    */

//**************************************************************************

    // time1 = time in [ms] for one rotation
    // time2 = time in [ms] between wind speed sensor and wind direction sensor
    if(time1_avg == 0){
      time1_avg = 0.1;
    }

    // Calculate only wind direction when time values ok
    if(time1_avg < 1000 && time2_avg < 1000){
      // Raw wind direction 0...360°, dir[°] = time2[ms] / time1[ms] *360
      rawwinddirection = time2_avg / time1_avg * 360;
    }
    // Wind direction with offset
    if((rawwinddirection + actconf.offset) > 360){
      winddirection = rawwinddirection + actconf.offset - 360;
    }
    else{
      winddirection = rawwinddirection + actconf.offset;
    }
    
    // Wind direction 0...180° for each boat side
    if(winddirection >= 0 && winddirection <= 180){
      winddirection2 = winddirection;
    }
    else{
      winddirection2 = 360 - winddirection;
    }
    // Wind direction resolution res[°] = 360 / time1
    dirresolution = 360 / (time1 * 10);  // now 100us counter
    if(dirresolution > 20.0){
      dirresolution = 0.0;
    }
    // Calculate only wind speed when time values ok
    if(time1_avg < 1000 && time2_avg < 1000){
      // Wind speed n[Hz] = 1 / time1[ms] *1000
      windspeed_hz = 1.0 / time1_avg * 1000;
    }

    // Eleminate the big start value direct after wind sensor start
    if(windspeed_hz > 100){
      windspeed_hz = 0;
    }

    // Wind speed, v[m/s] = (2 * Pi * n[Hz] * r[m]) / lamda[1]
    windspeed_mps = (2 * pi * windspeed_hz * radius) / lamda;
    // Calibration of wind speed data
    windspeed_mps = windspeed_mps * actconf.calslope + actconf.caloffset;
    // Wind speed, v[km/h] = v[m/s] * 3.6
    windspeed_kph = windspeed_mps * 3.6;
    // Wind speed, v[kn] = v[m/s] * 1.94384
    windspeed_kn = windspeed_mps * 1.94384;
    term3 = 0.0000222 * windspeed_kn;
    term3 *= windspeed_kn;
    term3 *= windspeed_kn;
    term2 = 0.0034132 * windspeed_kn;
    term2 *= windspeed_kn;
    term1 = 0.2981666 * windspeed_kn;
    // Wind speed v[bft] = 0.0000222 * v³[kn] - 0.0034132 * v²[kn] + 0.2981666 * v[kn] + 0.1467082
    windspeed_bft = roundFloat2Int(term3 - term2 + term1 + 0.1467082);
    // Limiting wind speed for bft lower than 12
    if(windspeed_bft > 12){
     windspeed_bft = 12;
    }
  }
}
