package be.abracadabja.mpc; import android.bluetooth.*; import android.bluetooth.le.*; import android.os.Handler; import android.content.*;
public class EssaiLiaison{static Liaison l; static int partis; static StringBuilder j=new StringBuilder();
 static void ok(boolean c,String m){System.out.println((c?"OK    ":"ECHEC ")+m+"   ["+l.etat+" | "+l.resume()+"]"); if(!c){System.out.println(j);System.exit(1);}}
 static BluetoothGattServerCallback r(){return BluetoothManager.s.r;} static void t(long d){Handler.avance(d);}
 static void lie(BluetoothDevice d){r().onConnectionStateChange(d,0,2);} static void coupe(BluetoothDevice d){r().onConnectionStateChange(d,19,0);} static void abo(BluetoothDevice d,int v){r().onDescriptorWriteRequest(d,1,null,false,true,0,new byte[]{(byte)v,0});}
 static boolean pub(){return BluetoothLeAdvertiser.c!=null;}
 public static void main(String[] a){l=Liaison.prendre(new Context()); l.suivi=new Liaison.Suivi(){public void change(){} public void note(String s){j.append(Handler.t+" "+s+"\n");} public void recuBle(byte[] d){} public void recuUsb(byte[] d,int o,int n){} public void parti(){partis++;}};
  BluetoothDevice m=new BluetoothDevice("40:FD","MPC Live III"),w=new BluetoothDevice("AA:01","Galaxy Watch");
  l.demarrer();t(500);ok(pub()&&!l.active(),"visible au demarrage");
  lie(w);t(30000);ok(!l.active()&&BluetoothManager.s.ajouts==1,"une montre ne declenche rien");
  lie(m);t(500);r().onCharacteristicReadRequest(m,1,0,null);t(100);abo(m,1);t(100);ok(l.active()&&!pub(),"connexion normale");
  for(int i=0;i<20;i++){l.envoyer(new byte[5]);t(15);} ok(partis==20&&BluetoothManager.s.envois==20,"20 paquets, un a la fois");
  t(60000);ok(l.active()&&BluetoothManager.s.ajouts==1,"aucune relance quand tout va bien");
  coupe(m);t(1000);ok(!l.active()&&!pub(),"coupure : invisible un instant");t(3500);ok(pub(),"puis visible");
  lie(m);t(1000);r().onCharacteristicReadRequest(m,1,0,null);t(3000);ok(!l.active(),"lu, pas encore redemande");t(2500);ok(l.active(),"reprise sans nouvelle demande");
  abo(m,1);t(100);ok(l.active(),"demande tardive sans effet");coupe(m);t(5000);
  lie(m);t(7000);ok(BluetoothManager.s.ajouts==1,"MIDI non trouve : on attend 8 s");t(2000);ok(BluetoothManager.s.ajouts==2,"premiere relance du service");
  r().onCharacteristicReadRequest(m,1,0,null);abo(m,1);t(200);ok(l.active(),"trouve apres relance");t(30000);ok(BluetoothManager.s.ajouts==2,"plus de relance ensuite");coupe(m);t(5000);
  lie(m);t(40000);ok(BluetoothManager.s.ajouts==5&&l.active(),"3 relances au plus, puis envoi quand meme");
  l.devant(false);t(100);ok(l.active(),"arriere-plan : liaison gardee");coupe(m);t(6000);ok(pub()&&BluetoothManager.s.s!=null,"arriere-plan : service present, visible 10 min");t(620000);ok(!pub()&&BluetoothManager.s.s!=null,"puis cache, service present");
  lie(m);t(500);r().onCharacteristicReadRequest(m,1,0,null);abo(m,1);t(100);ok(l.active(),"la MPC trouve le MIDI application cachee");
  l.devant(true);t(100);ok(l.active(),"retour a l'ecran");
  l.relancer();t(1000);ok(!l.active()&&BluetoothManager.s.s!=null,"RELANCER garde le service");t(4000);ok(pub(),"RELANCER : visible");
  BluetoothAdapter.on=false;Context.rec.onReceive(null,new Intent(10));t(500);ok(l.niveau==2&&!l.ouverte(),"Bluetooth eteint");BluetoothAdapter.on=true;Context.rec.onReceive(null,new Intent(12));t(500);ok(pub()&&l.ouverte(),"Bluetooth rallume");
  m.bond=11;lie(m);t(20000);int k=BluetoothManager.s.ajouts;ok(k==1,"pas de relance pendant l'association");m.bond=12;t(8000);ok(BluetoothManager.s.ajouts==2,"relance une fois l'association finie");
  l.quitter();t(1200);ok(!l.ouverte()&&BluetoothGattServer.ferme,"Quitter ferme tout");}}