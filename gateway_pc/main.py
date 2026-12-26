import json
import queue
import threading
import time
import uuid
import requests
import paho.mqtt.client as mqtt
from datetime import datetime, timezone

# ================= CONFIG =================

# IMPORTANT : meme prefixe que dans les projets ESP32
PREFIX = "poulailler-k7x92/"

FIREBASE_URL = (
    "https://poulailler-iot-default-rtdb."
    "europe-west1.firebasedatabase.app"
)

MQTT_BROKER = "broker.hivemq.com"
MQTT_PORT = 1883

TOPICS = [
    PREFIX + "capteurs/temperature",
    PREFIX + "capteurs/humidite",
    PREFIX + "capteurs/lumiere",
    PREFIX + "capteurs/eau",
    PREFIX + "capteurs/alerte",
]

CMD_PORTE = PREFIX + "commandes/porte"
CMD_VENTILO = PREFIX + "commandes/ventilo"
CMD_LED = PREFIX + "commandes/led"
CMD_BUZZER = PREFIX + "commandes/buzzer"

# ================= SEUILS =================
# Chaque alerte a un seuil d'activation et un seuil de desactivation
# (hysteresis) pour eviter les basculements repetes.

AUTOMATION = True

TEMP_WARN_ON, TEMP_WARN_OFF = 28.0, 26.0      # ventilateur + LED orange
TEMP_ALARM_ON, TEMP_ALARM_OFF = 32.0, 30.0    # LED rouge + buzzer
HUM_HIGH_ON, HUM_HIGH_OFF = 70.0, 65.0        # ventilateur + LED orange
WATER_LOW_ON, WATER_LOW_OFF = 20.0, 25.0      # LED orange + buzzer (eau < seuil)

LIGHT_OPEN = 50    # % : ouvrir la porte au-dessus
LIGHT_CLOSE = 20   # % : fermer la porte en dessous

RESEND_INTERVAL = 60          # secondes : renvoi periodique des commandes
CONTROLE_POLL_INTERVAL = 2    # secondes : lecture de controle/ dans Firebase
HISTORIQUE_INTERVAL = 60      # secondes : 1 mesure par capteur dans historique/
HISTORIQUE_TOUJOURS = ("alerte",)  # evenements toujours enregistres

# ================= MODE AUTO / MANUEL =================
# Firebase "controle/" (ecrit par l'interface Web, lu par Python) :
#   mode    : "AUTO" ou "MANUEL"
#   porte   : "OPEN" ou "CLOSE"   (utilise seulement en mode MANUEL)
#   ventilo : "ON" ou "OFF"       (utilise seulement en mode MANUEL)
#
# Firebase "etat/" (ecrit par Python, lu par l'interface Web) :
#   etat reel des actionneurs + alarmes actives.
#
# Regles :
#   - AUTO   : porte et ventilateur suivent les capteurs.
#   - MANUEL : porte et ventilateur suivent controle/.
#              Securite : temperature critique => ventilateur force ON.
#   - LED et buzzer restent TOUJOURS automatiques (alarmes).

VALID_CONTROLE = {
    "mode": ("AUTO", "MANUEL"),
    "porte": ("OPEN", "CLOSE"),
    "ventilo": ("ON", "OFF"),
}
DEFAULT_CONTROLE = {"mode": "AUTO", "porte": "CLOSE", "ventilo": "OFF"}

# ================= ETAT =================

# Les callbacks MQTT et le thread de lecture Firebase modifient le meme
# etat : le verrou evite qu'ils le fassent en meme temps.
state_lock = threading.RLock()

last_cmd = {}
last_resend = time.time()

temp_warning = False
temp_critical = False
humidity_high = False
water_low = False

# Acquittements independants
ack_temp = False
ack_water = False

# Decision automatique de la porte (None = pas encore de mesure de lumiere)
auto_porte = None

# Commande en cours (copie locale de controle/)
controle = dict(DEFAULT_CONTROLE)

# Derniere commande envoyee a chaque actionneur (pour etat/)
actionneurs = {"porte": None, "ventilo": None, "led": None, "buzzer": None}
last_etat_sent = None


# ================= FIREBASE (ecriture) =================

# Les requetes HTTP sont faites dans un thread separe : sinon elles
# bloquent la boucle MQTT (keepalive, automatisation) a chaque message.
firebase_queue = queue.Queue(maxsize=500)


def firebase_write(method, path, data):
    try:
        firebase_queue.put_nowait((method, path, data))
    except queue.Full:
        print("[ERREUR FIREBASE] File pleine, ecriture ignoree:", path)


# Date (time.time()) du dernier ajout dans historique/ pour chaque capteur
last_historique = {}


def send_to_firebase(topic, data):
    sensor = topic.split("/")[-1]
    record = {
        "valeur": data,
        "date": datetime.now(timezone.utc).isoformat(),
    }

    # Derniere valeur : a chaque mesure (affichage en direct)
    firebase_write("put", f"capteurs/{sensor}", record)

    # Historique : 1 mesure par minute et par capteur (graphiques + ML),
    # sauf les evenements (bouton d'acquittement) toujours enregistres.
    now = time.time()
    if (sensor in HISTORIQUE_TOUJOURS
            or now - last_historique.get(sensor, 0) >= HISTORIQUE_INTERVAL):
        last_historique[sensor] = now
        firebase_write("post", f"historique/{sensor}", record)
        print(f"[HISTORIQUE] {sensor} enregistre")


def firebase_worker():
    http = requests.Session()
    while True:
        method, path, data = firebase_queue.get()
        try:
            r = http.request(method.upper(), f"{FIREBASE_URL}/{path}.json",
                             json=data, timeout=10)
            r.raise_for_status()
            if method != "post":
                print(f"[FIREBASE] {path} mis a jour")
        except requests.RequestException as error:
            print("[ERREUR FIREBASE]", path, error)
        finally:
            firebase_queue.task_done()


def publish_etat():
    """Ecrit etat/ dans Firebase, seulement s'il a change."""
    global last_etat_sent

    etat = {
        "mode": controle["mode"],
        "porte": actionneurs["porte"],
        "ventilo": actionneurs["ventilo"],
        "led": actionneurs["led"],
        "buzzer": actionneurs["buzzer"],
        "alarmes": {
            "temperature_elevee": temp_warning,
            "temperature_critique": temp_critical,
            "humidite_elevee": humidity_high,
            "eau_faible": water_low,
        },
    }
    if etat == last_etat_sent:
        return
    last_etat_sent = etat
    firebase_write("put", "etat", dict(etat, date=datetime.now(timezone.utc).isoformat()))


# ================= COMMANDES MQTT =================

def send_cmd(client, topic, message):
    if last_cmd.get(topic) == message:
        return
    if not client.is_connected():
        return  # sera renvoyee au prochain calcul
    last_cmd[topic] = message
    actionneurs[topic.split("/")[-1]] = message
    client.publish(topic, message)
    print(f"[CMD] {topic.split('/')[-1]} -> {message}")


def update_outputs(client):
    """Calcule et envoie les 4 commandes a partir de l'etat courant."""
    manuel = controle["mode"] == "MANUEL"

    # Porte
    if manuel:
        send_cmd(client, CMD_PORTE, controle["porte"])
    elif auto_porte is not None:
        send_cmd(client, CMD_PORTE, auto_porte)

    # Ventilateur
    if manuel:
        # Securite : la temperature critique force la ventilation
        ventilo_on = controle["ventilo"] == "ON" or temp_critical
    else:
        ventilo_on = temp_warning or humidity_high
    send_cmd(client, CMD_VENTILO, "ON" if ventilo_on else "OFF")

    # LED : priorite a l'alarme critique (toujours automatique)
    if temp_critical:
        send_cmd(client, CMD_LED, "ROUGE")
    elif temp_warning or humidity_high or water_low:
        send_cmd(client, CMD_LED, "ORANGE")
    else:
        send_cmd(client, CMD_LED, "VERT")

    # Buzzer : alarme non acquittee (temperature critique ou manque d'eau)
    ringing = (temp_critical and not ack_temp) or (water_low and not ack_water)
    send_cmd(client, CMD_BUZZER, "ON" if ringing else "OFF")

    publish_etat()


# ================= AUTOMATISATION =================

def hysteresis(active, value, on_threshold, off_threshold, below=False):
    """Retourne le nouvel etat d'une alerte avec seuils on/off distincts."""
    if below:  # alerte quand la valeur est BASSE
        if not active and value < on_threshold:
            return True
        if active and value >= off_threshold:
            return False
    else:      # alerte quand la valeur est HAUTE
        if not active and value >= on_threshold:
            return True
        if active and value < off_threshold:
            return False
    return active


def automation(client, sensor, data):
    global temp_warning, temp_critical, humidity_high, water_low
    global ack_temp, ack_water, auto_porte

    if sensor == "temperature":
        temp = float(data["temperature"])
        temp_warning = hysteresis(temp_warning, temp, TEMP_WARN_ON, TEMP_WARN_OFF)
        temp_critical = hysteresis(temp_critical, temp, TEMP_ALARM_ON, TEMP_ALARM_OFF)

        if not temp_critical:
            ack_temp = False

    elif sensor == "humidite":
        hum = float(data["humidite"])
        was_high = humidity_high
        humidity_high = hysteresis(humidity_high, hum, HUM_HIGH_ON, HUM_HIGH_OFF)

        if humidity_high and not was_high:
            print("[ALERTE] Humidite elevee :", hum, "%")

    elif sensor == "eau":
        water = float(data["eau"])
        was_low = water_low
        water_low = hysteresis(water_low, water, WATER_LOW_ON, WATER_LOW_OFF, below=True)

        if not water_low:
            ack_water = False
        if water_low and not was_low:
            print("[ALERTE] Niveau d'eau faible :", water, "%")

    elif sensor == "lumiere":
        light = float(data["lumiere"])

        # Entre les deux seuils : on garde la derniere decision
        if light >= LIGHT_OPEN:
            auto_porte = "OPEN"
        elif light <= LIGHT_CLOSE:
            auto_porte = "CLOSE"

    elif sensor == "alerte":
        if data.get("alerte") == "ACQUITTEE":
            # On n'acquitte que les alarmes actuellement actives
            if temp_critical:
                ack_temp = True
            if water_low:
                ack_water = True

    else:
        return

    update_outputs(client)


# ================= FIREBASE (lecture de controle/) =================

def apply_controle(client, new_data):
    """Valide controle/ lu dans Firebase et l'applique s'il a change."""
    if not isinstance(new_data, dict):
        return

    changed = False
    for key, allowed in VALID_CONTROLE.items():
        value = new_data.get(key)
        if value is None:
            continue
        if value not in allowed:
            print(f"[CONTROLE] Valeur ignoree {key}={value!r} (attendu {allowed})")
            continue
        if controle[key] != value:
            controle[key] = value
            changed = True

    if changed:
        print(f"[CONTROLE] mode={controle['mode']} porte={controle['porte']} "
              f"ventilo={controle['ventilo']}")
        update_outputs(client)


def controle_poller(client):
    http = requests.Session()
    url = f"{FIREBASE_URL}/controle.json"

    # Creation de controle/ au premier lancement
    try:
        r = http.get(url, timeout=10)
        r.raise_for_status()
        if r.json() is None:
            http.put(url, json=DEFAULT_CONTROLE, timeout=10).raise_for_status()
            print("[CONTROLE] controle/ cree avec les valeurs par defaut")
    except (requests.RequestException, ValueError) as error:
        print("[ERREUR CONTROLE]", error)

    while True:
        try:
            r = http.get(url, timeout=10)
            r.raise_for_status()
            data = r.json()
            with state_lock:
                apply_controle(client, data)
        except (requests.RequestException, ValueError) as error:
            print("[ERREUR CONTROLE]", error)
        time.sleep(CONTROLE_POLL_INTERVAL)


# ================= MQTT CALLBACKS =================

def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code == 0:
        print("[MQTT] Connecté à HiveMQ")
        for topic in TOPICS:
            client.subscribe(topic)
            print("[MQTT] Abonné:", topic)
    else:
        print("[MQTT] Connexion échouée:", reason_code)


def on_message(client, userdata, msg):
    global last_resend

    payload = msg.payload.decode("utf-8", errors="replace")
    print(f"\n[MQTT] {msg.topic}: {payload}")

    try:
        data = json.loads(payload)
    except json.JSONDecodeError:
        print("[ERREUR] JSON invalide:", payload)
        return

    if not isinstance(data, dict):
        print("[ERREUR] Objet JSON attendu:", payload)
        return

    send_to_firebase(msg.topic, data)

    if AUTOMATION:
        with state_lock:
            # Renvoi periodique : l'ESP32 des actionneurs a pu redemarrer
            if time.time() - last_resend >= RESEND_INTERVAL:
                last_cmd.clear()
                last_resend = time.time()

            sensor = msg.topic.split("/")[-1]
            try:
                automation(client, sensor, data)
            except (KeyError, ValueError, TypeError, AttributeError) as error:
                print("[ERREUR AUTOMATION]", error)


def on_disconnect(client, userdata, disconnect_flags, reason_code, properties):
    print("[MQTT] Déconnecté:", reason_code)
    with state_lock:
        last_cmd.clear()


# ================= MAIN =================

def main():
    client = mqtt.Client(
        mqtt.CallbackAPIVersion.VERSION2,
        # Suffixe aleatoire : sur un broker public, deux clients avec le meme
        # identifiant se deconnectent mutuellement en boucle.
        client_id=f"Poulailler_Firebase_PC_{uuid.uuid4().hex[:6]}",
    )

    client.on_connect = on_connect
    client.on_message = on_message
    client.on_disconnect = on_disconnect

    threading.Thread(target=firebase_worker, daemon=True).start()

    print("Connexion au broker HiveMQ...")
    client.connect(MQTT_BROKER, MQTT_PORT, 60)

    if AUTOMATION:
        threading.Thread(target=controle_poller, args=(client,), daemon=True).start()

    print("Passerelle Firebase démarrée !")
    client.loop_forever()


if __name__ == "__main__":
    main()
