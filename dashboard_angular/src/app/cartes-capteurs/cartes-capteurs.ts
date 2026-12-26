import { Component, computed, inject } from '@angular/core';
import { DELAI_HORS_LIGNE_MS } from '../firebase.config';
import { CapteurKey, PoulaillerService } from '../poulailler.service';

interface CarteCapteur {
  key: CapteurKey;
  titre: string;
  icone: string;
  unite: string;
  decimales: number;
}

const CARTES: CarteCapteur[] = [
  { key: 'temperature', titre: 'Température', icone: '🌡️', unite: '°C', decimales: 1 },
  { key: 'humidite', titre: 'Humidité', icone: '💦', unite: '%', decimales: 0 },
  { key: 'lumiere', titre: 'Luminosité', icone: '☀️', unite: '%', decimales: 0 },
  { key: 'eau', titre: "Niveau d'eau", icone: '💧', unite: '%', decimales: 0 },
];

// Valeurs actuelles des capteurs (capteurs/) + etat des actionneurs (etat/)
@Component({
  selector: 'app-cartes-capteurs',
  template: `
    <section class="grille-cartes">
      @for (c of cartes(); track c.key) {
        <article class="carte" [class.perimee]="c.perimee">
          <div class="carte-titre">{{ c.icone }} {{ c.titre }}</div>
          @if (c.mesure) {
            <div class="carte-valeur">
              {{ c.mesure.valeur.toFixed(c.decimales) }}<span class="unite">{{ c.unite }}</span>
            </div>
            <div class="carte-info">
              @if (c.perimee) { ⚠️ pas de mise à jour depuis {{ c.age }} }
              @else { mis à jour il y a {{ c.age }} }
            </div>
          } @else {
            <div class="carte-valeur vide">--</div>
            <div class="carte-info">aucune donnée</div>
          }
        </article>
      }
    </section>

    <section class="grille-cartes">
      <article class="carte">
        <div class="carte-titre">🚪 Porte</div>
        <div class="carte-etat">{{ porte() }}</div>
      </article>
      <article class="carte">
        <div class="carte-titre">🌀 Ventilateur</div>
        <div class="carte-etat">{{ ventilo() }}</div>
      </article>
      <article class="carte">
        <div class="carte-titre">💡 LED</div>
        <div class="carte-etat">
          <span class="pastille" [attr.data-couleur]="etat()?.led"></span>{{ etat()?.led ?? '--' }}
        </div>
      </article>
      <article class="carte">
        <div class="carte-titre">🔊 Buzzer</div>
        <div class="carte-etat">{{ buzzer() }}</div>
      </article>
    </section>
  `,
})
export class CartesCapteurs {
  private readonly service = inject(PoulaillerService);
  protected readonly etat = this.service.etat;

  protected readonly cartes = computed(() => {
    const capteurs = this.service.capteurs();
    const now = this.service.maintenant();
    return CARTES.map((c) => {
      const mesure = capteurs[c.key];
      const ageMs = mesure ? now - mesure.date.getTime() : 0;
      return { ...c, mesure, age: formatAge(ageMs), perimee: !!mesure && ageMs > DELAI_HORS_LIGNE_MS };
    });
  });

  protected readonly porte = computed(() => {
    const p = this.etat()?.porte;
    return p === 'OPEN' ? 'Ouverte' : p === 'CLOSE' ? 'Fermée' : '--';
  });
  protected readonly ventilo = computed(() => onOff(this.etat()?.ventilo));
  protected readonly buzzer = computed(() => onOff(this.etat()?.buzzer));
}

function onOff(v: string | null | undefined): string {
  return v === 'ON' ? 'En marche' : v === 'OFF' ? 'Arrêté' : '--';
}

function formatAge(ms: number): string {
  const s = Math.max(0, Math.round(ms / 1000));
  if (s < 60) return `${s} s`;
  if (s < 3600) return `${Math.floor(s / 60)} min`;
  return `${Math.floor(s / 3600)} h`;
}
