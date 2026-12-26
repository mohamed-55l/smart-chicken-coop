import { Component, computed, inject, signal } from '@angular/core';
import { Controle, PoulaillerService } from '../poulailler.service';

// Commandes manuelles : ecrit dans controle/, Python les applique.
// Angular ne parle JAMAIS directement aux ESP32.
@Component({
  selector: 'app-controle-manuel',
  template: `
    <section class="panneau">
      <h2>🎛️ Contrôle</h2>

      <div class="ligne">
        <span>Mode</span>
        <div class="segment">
          <button [class.actif]="mode() === 'AUTO'" [disabled]="envoi()" (click)="passerEnAuto()">🤖 Auto</button>
          <button [class.actif]="mode() === 'MANUEL'" [disabled]="envoi()" (click)="passerEnManuel()">🖐️ Manuel</button>
        </div>
      </div>

      <div class="ligne">
        <span>🚪 Porte</span>
        <div class="segment">
          <button [class.actif]="manuel() && controle()?.porte === 'OPEN'" [disabled]="!manuel() || envoi()"
                  (click)="envoyer({ porte: 'OPEN' })">Ouvrir</button>
          <button [class.actif]="manuel() && controle()?.porte === 'CLOSE'" [disabled]="!manuel() || envoi()"
                  (click)="envoyer({ porte: 'CLOSE' })">Fermer</button>
        </div>
      </div>

      <div class="ligne">
        <span>🌀 Ventilateur</span>
        <div class="segment">
          <button [class.actif]="manuel() && controle()?.ventilo === 'ON'" [disabled]="!manuel() || envoi()"
                  (click)="envoyer({ ventilo: 'ON' })">Marche</button>
          <button [class.actif]="manuel() && controle()?.ventilo === 'OFF'" [disabled]="!manuel() || envoi()"
                  (click)="envoyer({ ventilo: 'OFF' })">Arrêt</button>
        </div>
      </div>

      @if (!manuel()) {
        <p class="discret">Mode automatique : la porte et le ventilateur suivent les capteurs.</p>
      }
      @if (ventiloForce()) {
        <p class="avertissement">⚠️ Ventilateur forcé en marche : température critique (sécurité).</p>
      }
      @if (enAttente()) {
        <p class="discret">⏳ Commande envoyée, en attente de la passerelle Python…</p>
      }
      <p class="discret">La LED et le buzzer restent toujours automatiques.</p>
      @if (erreur()) {
        <p class="avertissement">❌ {{ erreur() }}</p>
      }
    </section>
  `,
})
export class ControleManuel {
  private readonly service = inject(PoulaillerService);
  protected readonly controle = this.service.controle;
  private readonly etat = this.service.etat;

  protected readonly envoi = signal(false);
  protected readonly erreur = signal<string | null>(null);

  protected readonly mode = computed(() => this.controle()?.mode ?? 'AUTO');
  protected readonly manuel = computed(() => this.mode() === 'MANUEL');

  // Demande "arret" mais etat reel "marche" a cause de la securite
  protected readonly ventiloForce = computed(
    () =>
      this.manuel() &&
      this.controle()?.ventilo === 'OFF' &&
      this.etat()?.ventilo === 'ON' &&
      this.etat()?.alarmes.temperature_critique === true,
  );

  // La commande n'est pas encore appliquee par Python
  protected readonly enAttente = computed(() => {
    const c = this.controle();
    const e = this.etat();
    if (!c || !e) return false;
    if (c.mode !== e.mode) return true;
    if (c.mode !== 'MANUEL') return false;
    return c.porte !== e.porte || (c.ventilo !== e.ventilo && !this.ventiloForce());
  });

  protected passerEnAuto(): void {
    this.envoyer({ mode: 'AUTO' });
  }

  // On part de l'etat reel : passer en manuel ne bouge rien tout de suite.
  protected passerEnManuel(): void {
    const e = this.etat();
    this.envoyer({
      mode: 'MANUEL',
      porte: e?.porte ?? 'CLOSE',
      ventilo: e?.ventilo ?? 'OFF',
    });
  }

  protected async envoyer(changes: Partial<Controle>): Promise<void> {
    this.envoi.set(true);
    this.erreur.set(null);
    try {
      await this.service.envoyerControle(changes);
    } catch (e) {
      this.erreur.set(e instanceof Error ? e.message : String(e));
    } finally {
      this.envoi.set(false);
    }
  }
}
