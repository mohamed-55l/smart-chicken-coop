import { Component, computed, inject } from '@angular/core';
import { DatePipe } from '@angular/common';
import { Alarmes, PoulaillerService } from '../poulailler.service';

const LIBELLES: { key: keyof Alarmes; texte: string; niveau: 'orange' | 'rouge' }[] = [
  { key: 'temperature_critique', texte: '🔥 Température critique (≥ 32 °C)', niveau: 'rouge' },
  { key: 'temperature_elevee', texte: '🌡️ Température élevée (≥ 28 °C)', niveau: 'orange' },
  { key: 'humidite_elevee', texte: '💦 Humidité élevée (≥ 70 %)', niveau: 'orange' },
  { key: 'eau_faible', texte: "💧 Niveau d'eau faible (< 20 %)", niveau: 'orange' },
];

// Alarmes actives, lues dans etat/alarmes (calculees par Python)
@Component({
  selector: 'app-alertes',
  imports: [DatePipe],
  template: `
    <section class="panneau">
      <h2>🚨 Alertes</h2>
      @if (!etat()) {
        <p class="discret">En attente de etat/ (lancez main.py).</p>
      } @else if (actives().length === 0) {
        <p class="ok">✅ Aucune alarme : tout est normal.</p>
      } @else {
        <ul class="liste-alertes">
          @for (a of actives(); track a.key) {
            <li [class]="a.niveau">{{ a.texte }}</li>
          }
        </ul>
        @if (acquittee()) {
          <p class="discret">🔇 Alarme sonore acquittée (le buzzer est arrêté, l'alarme reste affichée).</p>
        }
      }
      @if (dernierAcquittement(); as d) {
        <p class="discret">Dernier appui sur le bouton : {{ d | date: 'HH:mm:ss' }}</p>
      }
    </section>
  `,
})
export class Alertes {
  private readonly service = inject(PoulaillerService);
  protected readonly etat = this.service.etat;
  protected readonly dernierAcquittement = this.service.dernierAcquittement;

  protected readonly actives = computed(() => {
    const alarmes = this.etat()?.alarmes;
    return alarmes ? LIBELLES.filter((l) => alarmes[l.key]) : [];
  });

  // Alarme sonore active mais buzzer coupe => acquittee par le bouton
  protected readonly acquittee = computed(() => {
    const e = this.etat();
    if (!e) return false;
    const sonore = e.alarmes.temperature_critique || e.alarmes.eau_faible;
    return sonore && e.buzzer === 'OFF';
  });
}
