// Firmware update webpage
String Firmware(int num, String vname[20], String value[20])
{
 String hash = "";

 // Print all received get arguments
 for(int i = 0; i < num; i++)
  {
    String out = vname[i] + " : " + value[i];
    DebugPrintln(3, out);

    if(vname[i] == "password"){
      hash = value[i];
    }
  }

 DebugPrintln(3, "Send firmware.html");

 // Check page password
 if(actconf.crypt == 1 && (hash.length() == 0 || hash != cryptPassword(String(actconf.password)))){
   // Generate a new transaction ID
   transID();

   // Page content for password input
   String content;
   content +=F( "<!DOCTYPE html>");
   content +=F( "<html>");
   content +=F( "<head>");
   content +=F( "<title>Update Windsensor</title>");
   content +=F( "<link rel='stylesheet' type='text/css' href='/css'>");
   content +=F( "<meta http-equiv='content-type' content='text/html; charset=UTF-8'>");
   content +=F( "<meta name=viewport content='width=device-width, initial-scale=1'>");
   content +=F( "<script src='MD5.js' type='text/javascript'></script>");
   content +=F( " <style>");
  // content += CSS();
   content +=F( "</style>");
   content +=F( "</head>");
   content +=F( "<body>");

   content +=F( "<hr align='left'>");

   content +=F( "<h3>Password Required</h3>");
   content +=F( "<form id='pwdForm' action='firmware' method='get'><input size=20 type='text' name='password' id='password' onkeypress='return event.keyCode != 13;'><br/><br/><button TYPE='button' onClick='proc()'>Send</button></form>");
   content +=F( "<br>");
   content +=F( "<hr align='left'>");
   content +=F( "<br>");
   content +=F( "<form id='pwdForm2' action='/' method='get'><button type='button' onClick='document.getElementById(\"pwdForm2\").submit();'>Back</button></form>");
   content +=F( "</body>");
   content +=F( "</html>");

   return content;
 }
 else{
   // Generate a new transaction ID
   transID();

   // Page content
   String content;
   content +=F( "<!DOCTYPE html>");
   content +=F( "<html>");
   content +=F( "<head>");
   content +=F( "<meta http-equiv='content-type' content='text/html; charset=UTF-8'>");
   content +=F( "<meta name=viewport content='width=device-width, initial-scale=1'>");
   content +=F( "<title>Update Windsensor</title>");

   content +=F( "<link rel='stylesheet' type='text/css' href='/css'>");
   content +=F( " <style>");
  // content += CSS();
   content +=F( "</style>");

   content +=F( "<script type='text/javascript'>");
   // Enable the Update button only when a .bin/.wsb file is selected
   content +=F( "function check_file() {");
   content +=F( "var filename = document.upform.image.value;");
   content +=F( "var extension = filename.split('.');");
   content +=F( "extension = extension[extension.length - 1];");
   content +=F( "if(extension == 'bin' || extension == 'wsb'){");
   content +=F( "document.getElementById('sub').disabled=false;");
   content +=F( "}");
   content +=F( "else{");
   content +=F( "alert('Wrong file type!');");
   content +=F( "document.getElementById('sub').disabled=true;");
   content +=F( "}");
   content +=F( "}");
   content +=F( "</script>");

   content +=F( "</head>");
   content +=F( "<body>");

   content +=F( "<hr align='left'>");

   content +=F( "<h3>Firmware Update</h3>");

   content +=F( "<form name='upform' action='/update' method='post' enctype='multipart/form-data'>Select the firmware file to upload (firmware.bin):");
   content +=F( "<p>");
   content +=F( "<input type='file' required name='image' onchange='check_file()'>");
   content +=F( "<p>");
   content +=F( "<button type='submit' id='sub'>Update Firmware</button>");
   content +=F( "</form>");

   content +=F( "<br><b>Info:</b> A message is displayed after a successful update.");
   content +=F( "<hr align='left'>");
   content +=F( "<br>");
   content +=F( "<form action='/'>");
   content +=F( "<button type='submit'>Back</button>");
   content +=F( "</form>");
   content +=F( "</body>");
   content +=F( "</html>");

   return content;
 }
}
