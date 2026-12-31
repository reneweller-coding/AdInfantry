/**
 * @file World.cpp
 * @brief The game's rules; see World.h.
 * @author Rene Weller
 */
#include "World.h"

#include <algorithm>
#include <cmath>

namespace adinfantry
{

namespace
{

constexpr float FireRate[Ranks]   = { 5.0f, 5.0f, 2.5f, 2.5f };      ///< shots per second
constexpr int   ShotDamage[Ranks] = { 1, 10, 200, 2000 };            ///< every soldier counts five hits a second
constexpr float BlastRadius[Ranks] = { 0.0f, 0.0f, 1.5f, 2.6f };     ///< of a shot of the upper ranks
constexpr float RankScale[Ranks]  = { 1.0f, 1.18f, 1.6f, 2.3f };     ///< how much room a figure takes
constexpr float SquadTopSpeed     = 15.0f;
constexpr float LeftFlow          = 5.2f;    ///< the left gates' speed
constexpr float LeftSpacing       = 2.1f;
constexpr float RightFlow         = 7.0f;    ///< the right gates' speed once their barrier is gone
constexpr float RightSpacing      = 1.7f;
constexpr float TakeReach         = 2.35f;   ///< how near the squad's middle must be to a channel's middle
constexpr float NearZone          = 16.0f;   ///< from here on the crowd runs at the squad, across the kerbs too
constexpr float ContactTime       = 0.28f;   ///< seconds of scuffle until both sides fall
constexpr float BreakOut          = 76.0f;   ///< from here on the runners leave the column
constexpr float RunnerSpeed       = 6.6f;    ///< metres per second at least
constexpr int   RunnerGroup       = 8;
constexpr float ThrowFrom         = 64.0f, ThrowTo = 11.0f;   ///< where a giant throws stones
constexpr float DiveFrom          = 56.0f, DiveTo = 21.0f;    ///< where the sand giant goes under
constexpr float DiveTime          = 2.6f;
constexpr float FrostFrom         = 3.5f, FrostTo = 17.0f;    ///< the gates here freeze
constexpr float PowderRadius      = 2.7f;
constexpr float ReturnAfter       = 6.0f;    ///< seconds until a beaten squad may return

float clamp( float v, float a, float b )
{
    return std::min( std::max( v, a ), b );
}

/// The crowd's radius for jostling.
float bodyRadius( const EnemyS &e )
{
    switch ( e.m_kind )
    {
    case EnemyE::BRUTE: return 0.72f;
    case EnemyE::SHIELD: return 0.33f;
    case EnemyE::BARREL: return 0.3f;
    default: return 0.22f;
    }
}

/// @return what a charge gate is worth after its hits
int chargeWorth( const GateS &g )
{
    return std::min( 25 * g.m_value, -10 * g.m_value + int( g.m_hits / 12.0f * float( g.m_value ) ) );
}

} // namespace

int cardMax( CardE card )
{
    switch ( card )
    {
    case CardE::RECRUITS: return 999;
    case CardE::RATE: return 8;
    case CardE::PIERCE: return 5;
    case CardE::SUPPLY:
    case CardE::BOUNTY: return 6;
    case CardE::BOMBS:
    case CardE::POWDER:
    case CardE::RANGE:
    case CardE::RAPID:
    case CardE::FLAG: return 3;
    default: return 4;
    }
}

int World::columnOf( float x )
{
    return std::min( std::max( int( ( x + 0.5f * Cell * Columns ) / Cell ), 0 ), Columns - 1 );
}

int World::rowOf( float s )
{
    return std::min( std::max( int( ( s + 12.0f ) / Cell ), 0 ), Rows - 1 );
}

EventS &World::emit( EventE type, float x, float s, int value, float radius, GateE kind )
{
    static thread_local EventS nobody;
    if ( m_events.size() > 6000 ) return nobody;   // nobody listens (the checks)
    EventS e;
    e.m_type = type;
    e.m_x = x;
    e.m_s = s;
    e.m_value = value;
    e.m_radius = radius;
    e.m_kind = kind;
    m_events.push_back( e );
    return m_events.back();
}

void World::ranksFor( int count, int out[Ranks] )
{
    for ( int r = 0; r < Ranks; r++ ) out[r] = 0;
    // Written as digits first: rank 0 takes what does not fill a higher one; then the highest rank needed is split
    // back into ten smaller figures as long as there is room, so the squad grows evenly.
    int rest = std::max( count, 0 );
    int top = 0;
    out[0] = rest;
    while ( true )
    {
        int figures = 0;
        for ( int r = 0; r < Ranks; r++ ) figures += out[r];
        if ( figures <= MaxFigures || top >= Ranks - 1 ) break;
        const int merge = std::min( ( figures - MaxFigures + 8 ) / 9, out[top] / 10 );
        out[top] -= 10 * merge;
        out[top + 1] += merge;
        top++;
    }
    out[Ranks - 1] = std::min( out[Ranks - 1], MaxFigures );
}

void World::start( const LevelS &level, const UpgradesS &upgrades, unsigned seed, int players )
{
    m_level = level;
    m_upgrades = upgrades;
    m_seed = seed;
    m_rng.seed( seed ^ 0x5bd1e995u );
    m_lots.seed( seed );
    m_state = StateE::RUNNING;
    m_time = 0.0f;
    m_rapid = 0.0f;
    m_strike = level.m_charge;
    m_kills = m_total = 0;
    m_hurry = 1.0f;
    m_front = level.m_distance;
    m_flank = SpawnEdge;
    m_tally = TallyS{};
    m_enemies.clear();
    m_enemies.reserve( MaxEnemies );
    m_bosses.clear();
    m_rocks.clear();
    m_fires.clear();
    m_bullets.clear();
    m_left.clear();
    m_right.clear();
    m_bombs.clear();
    m_powder.clear();
    m_events.clear();
    std::fill( std::begin( m_cards ), std::end( m_cards ), 0 );
    m_offer.clear();
    m_dealt = m_cleared = 0;
    m_alive.clear();
    m_doors = DoorsS{};
    m_doors.m_present = level.m_doors;

    for ( const SegmentS &g : level.m_column ) m_total += g.m_count + g.m_brutes + g.m_shields + g.m_runners + g.m_barrels + ( g.m_boss > 0 ? 1 : 0 );

    m_best = 0;
    m_squads.assign( size_t( std::min( std::max( players, 1 ), MaxPlayers ) ), SquadS{} );
    for ( size_t p = 0; p < m_squads.size(); p++ )
    {
        if ( m_squads.size() > 1 ) m_squads[p].m_x = p ? 2.6f : -2.6f;
        const PackS &pack = level.m_pack[p];
        if ( pack.m_soldiers <= 0 ) setCount( int( std::lround( level.m_start * ( 1.0f + 0.5f * upgrades.m_start ) ) ) + 2 * upgrades.m_start, int( p ) );
        else setCount( pack.m_soldiers, int( p ) );
        for ( int t = 0; t < Trades; t++ ) for ( int i = 0; i < pack.m_trade[t]; i++ ) hire( TradeE( t ), int( p ) );
    }
    m_events.clear();

    // The column from its front into the haze.
    m_segment = 0;
    m_segmentLeft = -1;   // nothing begun yet
    m_shieldsLeft = 0;
    m_nextRow = level.m_distance - SpawnEdge;
    feedColumn( 0.0f );

    // The pattern: a letter or a pair, a number behind it repeats it.
    m_pattern.clear();
    for ( size_t i = 0; i < level.m_left.size(); )
    {
        const std::string &t = level.m_left;
        std::pair<char, char> code{ t[i], char( 0 ) };
        if ( t[i] == '(' && i + 3 < t.size() )
        {
            code = { t[i + 1], t[i + 2] };
            i += 3;
        }
        int n = 0;
        for ( i++; i < t.size() && t[i] >= '0' && t[i] <= '9'; i++ ) n = 10 * n + t[i] - '0';
        m_pattern.insert( m_pattern.end(), size_t( std::max( 1, n ) ), code );
    }
    m_leftIndex = 0;
    feedLeft();
    m_rightIndex = 0;
    m_rightEnd = BarrierAt - 6.0f;
    feedRight();
    buildGrid();
}

PackS World::pack( int p ) const
{
    PackS         out;
    const SquadS &q = m_squads[size_t( p )];
    out.m_soldiers = q.m_count;
    for ( int t = 0; t < Trades; t++ ) out.m_trade[t] = q.trade( TradeE( t ) );
    return out;
}

int World::count() const
{
    int n = 0;
    for ( const SquadS &q : m_squads ) n += q.m_count;
    return n;
}

void World::setCount( int count, int p )
{
    SquadS &q = m_squads[size_t( p )];
    q.m_count = std::min( std::max( count, 0 ), 999999 );
    m_best = std::max( m_best, this->count() );
    syncFigures( q, q.m_x, -0.5f );
}

bool World::hire( TradeE t, int p )
{
    SquadS &q = m_squads[size_t( p )];
    if ( q.trade( t ) >= MaxTrade ) return false;
    FigureS f;
    f.m_rank = int( t );
    f.m_x = q.m_x;
    f.m_s = 0.4f;
    f.m_pop = 1.0f;
    f.m_cool = random( 0.1f, 0.8f );
    f.m_phase = random( 0.0f, 6.28f );
    q.m_specialists.push_back( f );
    return true;
}

float World::damagePerSecond( int p ) const
{
    return float( m_squads[size_t( p )].m_count ) * 5.0f * ( 1.0f + 0.1f * m_upgrades.m_rate ) * ( 1.0f + 0.12f * float( card( CardE::RATE ) ) ) * ( m_rapid > 0.0f ? 2.0f : 1.0f );
}

float World::range() const
{
    return BulletRange * ( 1.0f + 0.12f * float( card( CardE::RANGE ) ) );
}

float World::bombRadius() const
{
    return 2.7f * ( 1.0f + 0.2f * float( card( CardE::BOMBS ) ) );
}

SquadS *World::nearest( float x )
{
    SquadS *best = nullptr;
    float   way = 1e9f;
    for ( SquadS &q : m_squads )
    {
        const float d = std::max( 0.0f, std::fabs( x - q.m_x ) - q.m_halfWidth );
        if ( q.m_count > 0 && d < way )
        {
            way = d;
            best = &q;
        }
    }
    return best;
}

int World::progress() const
{
    switch ( m_level.m_task.m_type )
    {
    case TaskE::TIME: return int( m_time );
    case TaskE::SIZE: return m_best;
    case TaskE::BARRIERS: return m_tally.m_barriers;
    case TaskE::BARRELS: return m_tally.m_powdered;
    case TaskE::GIANT: return int( m_tally.m_giant );
    case TaskE::NO_STRIKE: return m_tally.m_strikes;
    case TaskE::RUNNERS: return m_tally.m_runners;
    default: return m_tally.m_blast;
    }
}

int World::stars() const
{
    int  stars = STAR_WIN;
    bool atMost = false;
    if ( m_tally.m_fallen <= m_level.m_lossLimit ) stars |= STAR_LOSSES;
    switch ( m_level.m_task.m_type )
    {
    case TaskE::TIME:
    case TaskE::GIANT:
    case TaskE::NO_STRIKE:
    case TaskE::RUNNERS: atMost = true; break;
    default: break;
    }
    const int have = progress(), goal = m_level.m_goal;
    if ( atMost ? have <= goal : have >= goal ) stars |= STAR_TASK;
    return stars;
}

void World::step( float dt, const InputS &first, const InputS &second )
{
    const int parts = std::max( 1, int( std::ceil( dt * 50.0f - 0.001f ) ) );
    InputS    in[MaxPlayers] = { first, second };
    for ( int i = 0; i < parts && m_offer.empty(); i++ )
    {
        tick( dt / float( parts ), in );
        for ( InputS &p : in ) p.m_strike = false;
    }
}

void World::tick( float dt, const InputS *input )
{
    if ( m_state == StateE::RUNNING ) m_time += dt;   // the clock stops with the decision
    for ( size_t p = 0; p < m_squads.size(); p++ ) moveSquad( m_squads[p], dt, input[p] );
    if ( m_state == StateE::RUNNING )
    {
        const float before = m_strike;
        m_strike = std::min( 1.0f, m_strike + dt / 30.0f * ( 1.0f + 0.25f * m_upgrades.m_strike ) * ( 1.0f + 0.3f * float( card( CardE::RADIO ) ) ) * m_level.m_radio );
        if ( before < 1.0f && m_strike >= 1.0f ) emit( EventE::STRIKE_READY, m_squads[0].m_x, 0.0f );
        bool call = false;
        for ( size_t p = 0; p < m_squads.size(); p++ ) call = call || ( input[p].m_strike && m_squads[p].m_count > 0 );
        if ( call && m_strike >= 1.0f )
        {
            m_strike = 0.0f;
            m_tally.m_strikes++;
            emit( EventE::STRIKE, m_squads[0].m_x, 0.0f );
            for ( int i = 0; i < 7; i++ )
            {
                BombS b;
                b.m_x = ( i % 2 == 0 ? -2.6f : 2.6f ) + random( -0.4f, 0.4f );
                b.m_s = 5.0f + 4.6f * float( i );
                b.m_time = 0.65f + 0.13f * float( i );
                m_bombs.push_back( b );
            }
        }
        m_rapid = std::max( 0.0f, m_rapid - dt );
        for ( SquadS &q : m_squads )
        {
            fire( q, dt );
            // A beaten squad comes back with what its friend has collected for it.
            if ( q.m_count > 0 ) continue;
            q.m_down -= dt;
            if ( q.m_down < -9.0f ) q.m_reserve = std::max( q.m_reserve, 5 );
            if ( q.m_down <= 0.0f && q.m_reserve >= 5 )
            {
                standUp( q, q.m_reserve );
                q.m_reserve = 0;
            }
        }
    }
    buildGrid();
    if ( m_state == StateE::RUNNING )
    {
        for ( SquadS &q : m_squads ) fireSpecialists( q, dt );
    }
    moveDoors( dt );
    moveBullets( dt );
    moveBombs( dt );
    movePowder( dt );
    moveCrowd( dt );
    moveBosses( dt );
    moveRocks( dt );
    moveFires( dt );
    if ( m_state == StateE::RUNNING ) moveGates( dt );

    // Who fell leaves the lists; after a defeat the crowd runs past the camera and is gone.
    if ( m_state == StateE::LOST ) std::erase_if( m_enemies, []( const EnemyS &e ) { return e.m_s < -22.0f; } );
    std::erase_if( m_enemies, []( const EnemyS &e ) { return e.m_hp <= 0; } );
    std::erase_if( m_bosses, []( const BossS &b ) { return b.m_hp <= 0; } );
    std::erase_if( m_bullets, []( const BulletS &b ) { return b.m_damage <= 0; } );
    std::erase_if( m_left, []( const GateS &g ) { return g.m_s < -9.0f; } );
    std::erase_if( m_right, []( const GateS &g ) { return g.m_s < -9.0f || ( g.m_maxHp > 0 && g.m_hp <= 0 ); } );

    if ( m_state != StateE::RUNNING ) return;
    if ( m_level.m_endless )
    {
        // A wave is beaten when its last man is; then a card is dealt.
        const int through = int( m_segment ) + ( m_segmentLeft == 0 && m_shieldsLeft == 0 ? 1 : 0 );
        while ( m_cleared < through && m_cleared < int( m_alive.size() ) && m_alive[size_t( m_cleared )] <= 0 )
        {
            m_cleared++;
            emit( EventE::WAVE, 0.0f, 0.0f, m_cleared );
        }
        if ( m_offer.empty() && m_dealt < m_cleared ) deal();
    }
    else if ( m_enemies.empty() && m_bosses.empty() && m_segment >= m_level.m_column.size() )
    {
        m_state = StateE::WON;
        emit( EventE::WIN, m_squads[0].m_x, 0.0f, count() );
    }
}

// ---------------------------------------------------------------------------------------------------------- the cards

void World::deal()
{
    // The offer follows from the seed and the wave alone, so everybody gets the same on the same day.
    std::mt19937       mix( m_seed * 2654435761u + unsigned( m_dealt ) * 7919u + 13u );
    std::vector<CardE> all;
    m_dealt++;
    for ( int c = 0; c < Cards; c++ )
    {
        const CardE card = CardE( c );
        if ( m_cards[c] >= cardMax( card ) ) continue;
        if ( card == CardE::FLAG && m_dealt % 4 != 0 ) continue;   // a rare one
        all.push_back( card );
    }
    for ( size_t i = 0; i < 3 && i < all.size(); i++ )
    {
        std::swap( all[i], all[i + mix() % unsigned( all.size() - i )] );
        m_offer.push_back( all[i] );
    }
}

void World::choose( int i )
{
    if ( i < 0 || i >= int( m_offer.size() ) ) return;
    const CardE c = m_offer[size_t( i )];
    m_offer.clear();
    take( c );
}

void World::take( CardE c )
{
    m_cards[int( c )]++;
    for ( size_t p = 0; p < m_squads.size(); p++ )
    {
        SquadS &q = m_squads[p];
        switch ( c )
        {
        case CardE::RECRUITS:
            if ( q.m_count > 0 ) setCount( q.m_count + std::max( 15, q.m_count / 4 ), int( p ) );
            else q.m_reserve += 15;
            break;
        case CardE::SNIPER: hire( TradeE::SNIPER, int( p ) ); break;
        case CardE::FLAMER: hire( TradeE::FLAMER, int( p ) ); break;
        case CardE::MEDIC: hire( TradeE::MEDIC, int( p ) ); break;
        default: break;
        }
    }
    reprice();
}

void World::reprice()
{
    auto price = []( GateS &g, float factor )
    {
        if ( g.m_kind == GateE::PLUS || g.m_kind == GateE::CHARGE || g.m_kind == GateE::PERCENT ) g.m_value = int( std::ceil( float( g.m_base ) * factor - 0.001f ) );
    };
    for ( GateS &g : m_left ) if ( !g.m_done ) price( g, 1.0f + 0.4f * float( card( CardE::SUPPLY ) ) );
    for ( GateS &g : m_right ) if ( !g.m_done && g.m_maxHp == 0 ) price( g, 1.0f + 0.3f * float( card( CardE::BOUNTY ) ) );
}

// ---------------------------------------------------------------------------------------------------------- the squad

void World::moveSquad( SquadS &q, float dt, const InputS &input )
{
    float want = clamp( input.m_move, -1.0f, 1.0f ) * SquadTopSpeed;
    if ( input.m_hasTarget ) want = clamp( ( input.m_target - q.m_x ) * 9.0f, -SquadTopSpeed, SquadTopSpeed );
    if ( m_state != StateE::RUNNING ) want = 0.0f;
    q.m_v += ( want - q.m_v ) * ( 1.0f - std::exp( -16.0f * dt ) );
    q.m_x += q.m_v * dt;
    if ( std::fabs( q.m_x ) > SquadReach )
    {
        q.m_x = clamp( q.m_x, -SquadReach, SquadReach );
        q.m_v = 0.0f;
    }

    auto run = [&]( FigureS &f, float tx, float ts )
    {
        // Everybody runs along with the squad and, on top of it, to the own place.
        f.m_vx = 0.86f * q.m_v + clamp( ( tx - f.m_x ) * 9.0f, -13.0f, 13.0f );
        f.m_vs = clamp( ( ts - f.m_s ) * 9.0f, -13.0f, 13.0f );
        f.m_x = clamp( f.m_x + f.m_vx * dt, -WallX + 0.35f, WallX - 0.35f );
        f.m_s += f.m_vs * dt;
        f.m_phase += dt * ( 3.0f + 2.2f * std::sqrt( f.m_vx * f.m_vx + f.m_vs * f.m_vs ) );
        f.m_recoil = std::max( 0.0f, f.m_recoil - dt * 9.0f );
        f.m_pop = std::max( 0.0f, f.m_pop - dt * 3.0f );
    };
    for ( size_t i = 0; i < q.m_figures.size(); i++ ) run( q.m_figures[i], q.m_x + q.m_slotX[i], q.m_slotS[i] );

    // The specialists around the formation: flames in front, long rifles at the sides, medics behind.
    const float ahead = q.m_figures.empty() ? 0.6f : 0.45f + 0.35f * RankScale[q.m_figures.front().m_rank];
    int         seen[Trades] = {};
    for ( FigureS &f : q.m_specialists )
    {
        const int   k = seen[f.m_rank]++;
        const float side = k % 2 ? 1.0f : -1.0f;
        if ( f.m_rank == int( TradeE::FLAMER ) ) run( f, q.m_x + side * std::min( q.m_halfWidth, 0.42f + 0.85f * float( k / 2 ) ), ahead );
        else if ( f.m_rank == int( TradeE::SNIPER ) ) run( f, q.m_x + side * ( q.m_halfWidth + 0.42f ), -0.2f - 0.8f * float( k / 2 ) );
        else run( f, q.m_x + side * ( 0.4f + 0.75f * float( k / 2 ) ), -std::min( q.m_depth, 5.2f ) - 0.4f );
    }
}

void World::layOut( SquadS &q )
{
    std::stable_sort( q.m_figures.begin(), q.m_figures.end(), []( const FigureS &a, const FigureS &b ) { return a.m_rank > b.m_rank; } );
    const size_t n = q.m_figures.size();
    q.m_slotX.assign( n, 0.0f );
    q.m_slotS.assign( n, 0.0f );
    float area = 0.0f;
    for ( const FigureS &f : q.m_figures ) area += 0.25f * RankScale[f.m_rank] * RankScale[f.m_rank];
    // Two squads stay slimmer, so both find room in the lane.
    const float width = clamp( std::sqrt( area * ( m_squads.size() > 1 ? 1.0f : 1.45f ) ), 0.5f, m_squads.size() > 1 ? 4.2f : 5.3f );

    q.m_halfWidth = 0.3f;
    float  s = 0.0f;
    size_t i = 0;
    int    row = 0;
    while ( i < n )
    {
        // As many into this row as fit; the big ones come first, so they stand in front.
        const float gap = 0.5f * RankScale[q.m_figures[i].m_rank];
        size_t      j = i;
        float       used = 0.0f;
        while ( j < n && ( j == i || used + 0.5f * RankScale[q.m_figures[j].m_rank] <= width + 0.05f ) )
        {
            used += 0.5f * RankScale[q.m_figures[j].m_rank];
            j++;
        }
        float x = -0.5f * used + ( row % 2 == 1 && j < n ? 0.12f : 0.0f );
        for ( size_t k = i; k < j; k++ )
        {
            const float w = 0.5f * RankScale[q.m_figures[k].m_rank];
            q.m_slotX[k] = x + 0.5f * w;
            q.m_slotS[k] = s - 0.5f * ( gap - 0.5f );
            q.m_halfWidth = std::max( q.m_halfWidth, std::fabs( q.m_slotX[k] ) + 0.5f * w );
            x += w;
        }
        s -= 0.94f * gap;
        i = j;
        row++;
    }
    q.m_depth = std::max( 0.3f, -s );
}

void World::syncFigures( SquadS &q, float x, float s )
{
    int want[Ranks], have[Ranks] = {};
    ranksFor( q.m_count, want );
    for ( const FigureS &f : q.m_figures ) have[f.m_rank]++;

    // Promotions and demotions happen in place: a figure of a rank with too many takes the place that is missing.
    for ( int up = Ranks - 1; up >= 0; up-- )
    {
        for ( int step = 1; step < Ranks && have[up] < want[up]; step++ )
        {
            for ( int from : { up - step, up + step } )
            {
                if ( from < 0 || from >= Ranks ) continue;
                for ( FigureS &f : q.m_figures )
                {
                    if ( have[up] >= want[up] || have[from] <= want[from] ) break;
                    if ( f.m_rank != from ) continue;
                    f.m_rank = up;
                    f.m_pop = 1.0f;
                    have[from]--;
                    have[up]++;
                    if ( up > from ) emit( EventE::PROMOTE, f.m_x, f.m_s, up );
                }
            }
        }
    }
    // Too many: the ones nearest to the place of the loss go.
    for ( int r = 0; r < Ranks; r++ )
    {
        while ( have[r] > want[r] )
        {
            size_t at = q.m_figures.size();
            float  best = 1e9f;
            for ( size_t i = 0; i < q.m_figures.size(); i++ )
            {
                if ( q.m_figures[i].m_rank != r ) continue;
                const float dx = q.m_figures[i].m_x - x, ds = q.m_figures[i].m_s - s;
                if ( dx * dx + ds * ds < best )
                {
                    best = dx * dx + ds * ds;
                    at = i;
                }
            }
            if ( at >= q.m_figures.size() ) break;
            q.m_figures.erase( q.m_figures.begin() + ptrdiff_t( at ) );
            have[r]--;
        }
        while ( have[r] < want[r] )
        {
            FigureS f;
            f.m_rank = r;
            f.m_x = x + random( -0.9f, 0.9f );
            f.m_s = s + random( -0.6f, 0.6f );
            f.m_pop = 1.0f;
            f.m_phase = random( 0.0f, 6.28f );
            f.m_cool = random( 0.0f, 1.0f / FireRate[r] );
            q.m_figures.push_back( f );
            have[r]++;
        }
    }
    layOut( q );
}

void World::fire( SquadS &q, float dt )
{
    if ( m_enemies.empty() && m_bosses.empty() ) return;
    const float rate = ( 1.0f + 0.1f * m_upgrades.m_rate ) * ( 1.0f + 0.12f * float( card( CardE::RATE ) ) ) * ( m_rapid > 0.0f ? 2.0f : 1.0f );
    const int   pierce = m_upgrades.m_pierce + card( CardE::PIERCE );
    for ( FigureS &f : q.m_figures )
    {
        f.m_cool -= dt * rate;
        if ( f.m_cool > 0.0f ) continue;
        f.m_cool += 1.0f / FireRate[f.m_rank];
        if ( f.m_cool <= 0.0f ) f.m_cool = random( 0.0f, 1.0f / FireRate[f.m_rank] );
        f.m_recoil = 1.0f;
        BulletS b;
        b.m_rank = f.m_rank;
        b.m_x = f.m_x + 0.1f * RankScale[f.m_rank];
        b.m_s = b.m_from = f.m_s + 0.45f * RankScale[f.m_rank];
        b.m_y = 0.52f * RankScale[f.m_rank];
        b.m_vx = random( -1.5f, 1.5f );
        b.m_damage = ShotDamage[f.m_rank];
        if ( f.m_rank == 0 ) b.m_damage += int( 0.2f * float( pierce ) + random() );
        else b.m_damage += b.m_damage * pierce / 5;
        m_bullets.push_back( b );
        emit( EventE::SHOT, b.m_x, b.m_s, f.m_rank );
    }
}

void World::fireSpecialists( SquadS &q, float dt )
{
    if ( q.m_count <= 0 ) return;
    for ( FigureS &f : q.m_specialists )
    {
        f.m_cool -= dt * ( m_rapid > 0.0f ? 2.0f : 1.0f );
        if ( f.m_cool > 0.0f ) continue;
        if ( f.m_rank == int( TradeE::SNIPER ) ) snipe( f, q );
        else if ( f.m_rank == int( TradeE::FLAMER ) ) burn( f, q );
        else f.m_cool = 1.0f;
    }
    // Medics bring back who fell a moment ago.
    const int medics = q.trade( TradeE::MEDIC );
    if ( medics == 0 || q.m_wounded < 1.0f ) return;
    q.m_healed += dt * float( medics ) * std::max( 1.5f, 0.012f * float( q.m_count ) );
    const int back = std::min( int( q.m_healed ), int( q.m_wounded ) );
    if ( back < std::min( int( q.m_wounded ), std::max( 1, q.m_count / 100 ) ) ) return;
    q.m_healed -= float( back );
    q.m_wounded -= float( back );
    m_tally.m_saved += back;
    q.m_count += back;
    float x = q.m_x, s = -q.m_depth;
    for ( FigureS &f : q.m_specialists )
    {
        if ( f.m_rank != int( TradeE::MEDIC ) ) continue;
        f.m_recoil = 1.0f;
        x = f.m_x;
        s = f.m_s;
    }
    syncFigures( q, x, s );
    emit( EventE::HEAL, x, s, back );
}

void World::snipe( FigureS &f, const SquadS &q )
{
    // Who matters most: giants, then barrels, big ones, shields and runners, else the thick of it.
    const float sx = f.m_x, ss = f.m_s + 0.4f;
    auto        open = [&]( float x, float s )
    {
        if ( !m_doors.m_present || s < DoorAt ) return true;
        const float cross = sx + ( x - sx ) * ( DoorAt - ss ) / std::max( 0.1f, s - ss );
        return ( cross < 0.0f ? m_doors.m_left : m_doors.m_right ) < 0.5f;
    };
    float tx = 0.0f, ts = 0.0f, best = -1e9f;
    for ( const EnemyS &e : m_enemies )
    {
        if ( e.m_hp <= 0 || e.m_s < 2.5f || e.m_s > 72.0f ) continue;
        float score = -0.6f * e.m_s - 1.2f * std::fabs( e.m_x - sx );
        if ( e.m_kind == EnemyE::BARREL && e.m_s > 7.0f ) score += 60.0f;
        else if ( e.m_kind == EnemyE::BRUTE ) score += 45.0f;
        else if ( e.m_kind == EnemyE::SHIELD ) score += 32.0f;
        else if ( e.m_kind == EnemyE::RUNNER ) score += 40.0f;
        if ( score <= best || !open( e.m_x, e.m_s ) ) continue;
        best = score;
        tx = e.m_x;
        ts = e.m_s;
    }
    for ( const BossS &b : m_bosses )
    {
        if ( !b.open() || b.m_s > 85.0f || !open( b.m_x, b.m_s ) ) continue;
        best = 1e9f;
        tx = b.m_x;
        ts = b.m_s;
    }
    if ( best < -1e8f )
    {
        f.m_cool = 0.2f;
        return;
    }
    f.m_cool = random( 0.95f, 1.15f );
    f.m_recoil = 1.0f;
    const float len = std::max( 0.1f, std::sqrt( ( tx - sx ) * ( tx - sx ) + ( ts - ss ) * ( ts - ss ) ) );
    const float ux = ( tx - sx ) / len, us = ( ts - ss ) / len;
    // Through everybody on the line, the first twenty of them.
    static thread_local std::vector<std::pair<float, size_t>> hit;
    hit.clear();
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        const EnemyS &e = m_enemies[i];
        const float   dx = e.m_x - sx, ds = e.m_s - ss, along = dx * ux + ds * us;
        if ( e.m_hp <= 0 || along < 0.0f || along > 85.0f || std::fabs( dx * us - ds * ux ) > bodyRadius( e ) + 0.12f ) continue;
        hit.push_back( { along, i } );
    }
    std::sort( hit.begin(), hit.end() );
    const int per = 3 + int( 0.16f * float( q.m_count ) );
    float     end = 85.0f;
    for ( size_t k = 0; k < hit.size(); k++ )
    {
        if ( k >= 20 )
        {
            end = hit[k].first;
            break;
        }
        EnemyS &e = m_enemies[hit[k].second];
        damage( e, e.m_kind == EnemyE::PLAIN ? per : 4 * per, true );
    }
    for ( BossS &b : m_bosses )
    {
        const float dx = b.m_x - sx, ds = b.m_s - ss;
        if ( b.open() && dx * ux + ds * us > 0.0f && std::fabs( dx * us - ds * ux ) < b.m_radius ) damageBoss( b, 6 * per );
    }
    EventS &shot = emit( EventE::SNIPE, sx, ss );
    shot.m_x2 = sx + ux * end;
    shot.m_s2 = ss + us * end;
}

void World::burn( FigureS &f, const SquadS &q )
{
    f.m_cool = 0.1f;
    // The nearest one in reach says where the flame goes.
    const int r0 = rowOf( f.m_s ), r1 = rowOf( f.m_s + FlameReach );
    float     tx = 0.0f, ts = 0.0f, best = FlameReach * FlameReach;
    auto      each = [&]( auto what )
    {
        for ( int i = m_cellStart[size_t( r0 * Columns )]; i < m_cellStart[size_t( ( r1 + 1 ) * Columns )]; i++ ) what( m_enemies[size_t( m_order[size_t( i )] )] );
    };
    each( [&]( const EnemyS &e )
    {
        const float dx = e.m_x - f.m_x, ds = e.m_s - f.m_s, d2 = dx * dx + ds * ds;
        if ( e.m_hp <= 0 || d2 >= best || ds < 0.3f * std::fabs( dx ) ) return;
        best = d2;
        tx = dx;
        ts = ds;
    } );
    for ( const BossS &b : m_bosses )
    {
        const float dx = b.m_x - f.m_x, ds = b.m_s - f.m_s, d = std::max( 0.1f, std::sqrt( dx * dx + ds * ds ) - b.m_radius );
        if ( !b.open() || d * d >= best || ds < 0.0f ) continue;
        best = d * d;
        tx = dx;
        ts = ds;
    }
    if ( ts <= 0.0f ) return;
    f.m_recoil = 0.4f;
    const float len = std::sqrt( tx * tx + ts * ts ), ux = tx / len, us = ts / len;
    const float heat = 0.35f + 0.0016f * float( q.m_count );
    auto        within = [&]( float x, float s, float r )
    {
        const float dx = x - f.m_x, ds = s - f.m_s, along = dx * ux + ds * us;
        return along > 0.0f && along < FlameReach + r && std::fabs( dx * us - ds * ux ) < 0.35f + 0.24f * along + r;
    };
    each( [&]( EnemyS &e )
    {
        const int d = int( heat + random() );
        if ( d > 0 && e.m_hp > 0 && within( e.m_x, e.m_s, bodyRadius( e ) ) ) damage( e, d, true );
    } );
    for ( BossS &b : m_bosses )
    {
        if ( b.open() && within( b.m_x, b.m_s, b.m_radius ) ) damageBoss( b, std::max( 1, int( 12.0f * heat ) ) );
    }
    emit( EventE::FLAME, f.m_x, f.m_s + 0.6f ).m_x2 = ux;
}

void World::lose( SquadS &q, int soldiers, float x, float s )
{
    if ( soldiers <= 0 || m_state != StateE::RUNNING || q.m_count <= 0 ) return;
    const int gone = std::min( soldiers, q.m_count );
    q.m_count -= gone;
    m_tally.m_fallen += gone;
    if ( q.trade( TradeE::MEDIC ) > 0 ) q.m_wounded = std::min( q.m_wounded + 0.7f * float( gone ), 0.5f * float( std::max( 20, q.m_count ) ) );
    emit( EventE::LOSS, x, s, gone );
    syncFigures( q, x, s );
    if ( q.m_count > 0 ) return;
    q.m_wounded = 0.0f;
    if ( m_cards[int( CardE::FLAG )] > 0 )
    {
        m_cards[int( CardE::FLAG )]--;
        standUp( q, std::max( 20, m_best * 3 / 10 / int( m_squads.size() ) ) );
        return;
    }
    q.m_specialists.clear();
    q.m_down = ReturnAfter;
    q.m_reserve = 0;
    if ( count() > 0 ) return;
    m_state = StateE::LOST;
    emit( EventE::LOSE, x, s );
}

void World::standUp( SquadS &q, int soldiers )
{
    q.m_count = soldiers;
    syncFigures( q, q.m_x, -0.5f );
    emit( EventE::RETURN, q.m_x, 0.0f, soldiers );
    // Room to breathe: whoever stands around the flag is blown away.
    explode( q.m_x, 2.0f, 6.5f, 1 << 28, 1 << 24, true );
}

void World::gain( SquadS &q, int soldiers, float x )
{
    // Two players share: half for each, the odd one for both; a beaten squad saves its half for the return.
    if ( m_squads.size() == 1 )
    {
        q.m_count = std::min( q.m_count + soldiers, 999999 );
        syncFigures( q, x, 0.3f );
    }
    else
    {
        const int half = ( soldiers + 1 ) / 2;
        for ( SquadS &o : m_squads )
        {
            if ( o.m_count <= 0 )
            {
                o.m_reserve += half;
                continue;
            }
            o.m_count = std::min( o.m_count + half, 999999 );
            syncFigures( o, &o == &q ? x : o.m_x, 0.3f );
        }
    }
    m_best = std::max( m_best, count() );
}

// --------------------------------------------------------------------------------------------------- hits and blasts

bool World::damage( EnemyS &e, int amount, bool through )
{
    if ( e.m_shield > 0 && !through )
    {
        e.m_shield -= amount;
        e.m_flash = 0.6f;
        if ( e.m_shield > 0 )
        {
            emit( EventE::SHIELD_HIT, e.m_x, e.m_s );
            return false;
        }
        e.m_shield = 0;
        e.m_kind = EnemyE::PLAIN;
        emit( EventE::SHIELD_BREAK, e.m_x, e.m_s );
        return false;
    }
    e.m_hp -= amount;
    if ( e.m_hp > 0 )
    {
        e.m_flash = 1.0f;
        emit( EventE::HIT, e.m_x, e.m_s, e.m_tier );
        return false;
    }
    m_kills++;
    m_alive[e.m_wave]--;
    emit( EventE::KILL, e.m_x, e.m_s, e.m_tier + 8 * int( e.m_kind ) );
    if ( e.m_kind == EnemyE::BARREL ) m_powder.push_back( { e.m_x, e.m_s, 0.07f, e.m_tier } );
    return true;
}

bool World::damageBoss( BossS &b, int amount )
{
    if ( b.m_hp <= 0 ) return false;
    b.m_hp -= amount;
    b.m_flash = 1.0f;
    if ( b.m_hp > 0 )
    {
        emit( EventE::BOSS_HIT, b.m_x, b.m_s, amount );
        return false;
    }
    m_kills++;
    m_alive[b.m_wave]--;
    m_tally.m_giants[int( b.m_kind )]++;
    emit( EventE::BOSS_DEAD, b.m_x, b.m_s, int( b.m_kind ) );
    return true;
}

void World::damageBarrier( GateS &g, int amount, float x )
{
    if ( g.m_hp <= 0 ) return;
    g.m_hp -= int( std::ceil( float( amount ) * ( 1.0f + 0.25f * float( m_upgrades.m_crowbar + card( CardE::CROWBAR ) ) ) - 0.001f ) );
    g.m_shake = 1.0f;
    if ( g.m_hp > 0 )
    {
        emit( EventE::BARRIER_HIT, x, g.m_s );
        return;
    }
    g.m_hp = 0;
    g.m_done = true;
    m_tally.m_barriers++;
    emit( EventE::BARRIER_BREAK, ChannelX, g.m_s, g.m_maxHp );
}

int World::explode( float x, float s, float radius, int pool, int perHead, bool through )
{
    emit( EventE::EXPLOSION, x, s, 0, radius );
    const int c0 = columnOf( x - radius - 0.6f ), c1 = columnOf( x + radius + 0.6f );
    const int r0 = rowOf( s - radius - 0.6f ), r1 = rowOf( s + radius + 0.6f );
    int       fell = 0;
    for ( int r = r0; r <= r1 && pool > 0; r++ )
    {
        for ( int i = m_cellStart[size_t( r * Columns + c0 )]; i < m_cellStart[size_t( r * Columns + c1 + 1 )] && pool > 0; i++ )
        {
            EnemyS &e = m_enemies[size_t( m_order[size_t( i )] )];
            if ( e.m_hp <= 0 ) continue;
            const float dx = e.m_x - x, ds = e.m_s - s, reach = radius + 0.5f * bodyRadius( e );
            if ( dx * dx + ds * ds > reach * reach ) continue;
            const int d = std::min( { e.m_shield > 0 && !through ? e.m_shield : e.m_hp, pool, perHead } );
            fell += damage( e, d, through ) ? 1 : 0;
            pool -= d;
        }
    }
    return fell;
}

void World::moveBullets( float dt )
{
    GateS *barrier = nullptr;
    for ( GateS &g : m_right )
    {
        if ( g.m_hp > 0 )
        {
            barrier = &g;
            break;
        }
    }

    const float reachFar = range();
    for ( BulletS &b : m_bullets )
    {
        const float way = BulletSpeed * dt;
        const int   parts = std::max( 1, int( std::ceil( way / 0.42f ) ) );
        for ( int p = 0; p < parts && b.m_damage > 0; p++ )
        {
            const float s0 = b.m_s;
            b.m_s += way / float( parts );
            b.m_x += b.m_vx * dt / float( parts );
            if ( b.m_s - b.m_from > reachFar || std::fabs( b.m_x ) > WallX )
            {
                b.m_damage = 0;
                break;
            }
            // Steel: the barrier on the right and a shut door in the middle.
            if ( barrier && barrier->m_hp > 0 && s0 <= barrier->m_s && b.m_s > barrier->m_s - 0.3f
                 && b.m_x > ChannelX - ChannelHalf - 0.15f )
            {
                damageBarrier( *barrier, b.m_damage, b.m_x );
                if ( b.m_rank >= 2 ) emit( EventE::EXPLOSION, b.m_x, barrier->m_s - 0.4f, 0, 0.7f * BlastRadius[b.m_rank] );
                b.m_damage = 0;
                break;
            }
            if ( m_doors.m_present && s0 <= DoorAt && b.m_s > DoorAt && std::fabs( b.m_x ) < LaneHalf
                 && ( b.m_x < 0.0f ? m_doors.m_left : m_doors.m_right ) > 0.5f )
            {
                emit( EventE::BARRIER_HIT, b.m_x, DoorAt );
                b.m_damage = 0;
                break;
            }
            // A charge gate counts the hits, a frozen one loses its ice.
            const float out = std::fabs( b.m_x );
            if ( out > ChannelX - ChannelHalf - 0.6f )
            {
                for ( GateS &g : b.m_x < 0.0f ? m_left : m_right )
                {
                    if ( g.m_s > b.m_s ) break;
                    if ( g.m_done || g.m_maxHp > 0 || s0 > g.m_s || ( g.m_kind != GateE::CHARGE && g.m_ice <= 0.0f ) ) continue;
                    if ( g.m_half && ( out > PairSplit ? 1 : 2 ) != g.m_half ) continue;
                    g.m_shake = 1.0f;
                    if ( g.m_ice > 0.0f )
                    {
                        g.m_ice -= float( b.m_damage );
                        if ( g.m_ice <= 0.0f )
                        {
                            m_tally.m_thawed++;
                            emit( EventE::THAW, b.m_x, g.m_s );
                        }
                    }
                    else g.m_hits += float( b.m_damage );
                    emit( EventE::HIT, b.m_x, g.m_s, 0 );
                    b.m_damage = 0;
                    break;
                }
                if ( b.m_damage <= 0 ) break;
            }
            for ( BossS &o : m_bosses )
            {
                const float dx = o.m_x - b.m_x, ds = o.m_s - b.m_s;
                if ( !o.open() || dx * dx + ds * ds > o.m_radius * o.m_radius ) continue;
                damageBoss( o, b.m_damage );
                if ( b.m_rank >= 2 ) emit( EventE::EXPLOSION, b.m_x, b.m_s, 0, 0.7f * BlastRadius[b.m_rank] );
                b.m_damage = 0;
                break;
            }
            if ( b.m_damage <= 0 ) break;
            // The crowd: the nearest of those the bullet touches in this piece of its way.
            const int c0 = columnOf( b.m_x - 0.9f ), c1 = columnOf( b.m_x + 0.9f );
            const int r0 = rowOf( b.m_s - 0.9f ), r1 = rowOf( b.m_s + 0.9f );
            for ( int r = r0; r <= r1 && b.m_damage > 0; r++ )
            {
                for ( int i = m_cellStart[size_t( r * Columns + c0 )]; i < m_cellStart[size_t( r * Columns + c1 + 1 )]; i++ )
                {
                    EnemyS &e = m_enemies[size_t( m_order[size_t( i )] )];
                    if ( e.m_hp <= 0 ) continue;
                    const float dx = e.m_x - b.m_x, ds = e.m_s - b.m_s;
                    const float reach = bodyRadius( e ) + ( b.m_rank == 0 ? 0.12f : 0.2f );
                    if ( dx * dx + ds * ds > reach * reach ) continue;
                    if ( b.m_rank >= 2 )
                    {
                        explode( b.m_x, b.m_s, BlastRadius[b.m_rank], b.m_damage, b.m_damage );
                        b.m_damage = 0;
                        break;
                    }
                    const int d = std::min( e.m_shield > 0 ? e.m_shield : e.m_hp, b.m_damage );
                    damage( e, d );
                    b.m_damage -= d;
                    if ( b.m_damage <= 0 ) break;
                }
            }
        }
    }
}

void World::moveBombs( float dt )
{
    const float radius = bombRadius();
    for ( BombS &b : m_bombs )
    {
        b.m_time -= dt;
        if ( b.m_time > 0.0f ) continue;
        const int perHead = 4 + int( float( count() ) * 0.1f );
        explode( b.m_x, b.m_s, radius, 1 << 28, perHead, true );
        for ( BossS &o : m_bosses )
        {
            const float dx = o.m_x - b.m_x, ds = o.m_s - b.m_s, reach = o.m_radius + radius;
            if ( dx * dx + ds * ds < reach * reach ) damageBoss( o, 20 + 4 * count() );
        }
    }
    std::erase_if( m_bombs, []( const BombS &b ) { return b.m_time <= 0.0f; } );
}

void World::movePowder( float dt )
{
    // Taken out first: a blast may set off the next barrel.
    static thread_local std::vector<PowderS> now;
    now.clear();
    for ( PowderS &p : m_powder )
    {
        p.m_time -= dt;
        if ( p.m_time <= 0.0f ) now.push_back( p );
    }
    if ( now.empty() ) return;
    std::erase_if( m_powder, []( const PowderS &p ) { return p.m_time <= 0.0f; } );
    const int   cards = card( CardE::POWDER );
    const float radius = PowderRadius * ( 1.0f + 0.22f * float( cards ) );
    for ( const PowderS &p : now )
    {
        const int hp = TierHp[p.m_tier];
        const int fell = explode( p.m_x, p.m_s, radius, 1 << 28, ( 25 + 25 * cards ) * hp, true );
        m_tally.m_barrels++;
        m_tally.m_blast = std::max( m_tally.m_blast, fell );
        m_tally.m_powdered += fell;
        emit( EventE::BARREL, p.m_x, p.m_s, fell, radius );
        for ( BossS &o : m_bosses )
        {
            const float dx = o.m_x - p.m_x, ds = o.m_s - p.m_s, reach = o.m_radius + radius;
            if ( o.open() && dx * dx + ds * ds < reach * reach ) damageBoss( o, 80 * hp );
        }
        for ( SquadS &q : m_squads )
        {
            const float dx = std::max( 0.0f, std::fabs( p.m_x - q.m_x ) - q.m_halfWidth );
            const float ds = p.m_s > 0.0f ? p.m_s : std::max( 0.0f, -q.m_depth - p.m_s );
            if ( q.m_count > 0 && dx * dx + ds * ds < 1.7f * 1.7f ) lose( q, std::max( 3, q.m_count * 4 / 100 ), clamp( p.m_x, q.m_x - q.m_halfWidth, q.m_x + q.m_halfWidth ), std::min( 0.0f, p.m_s ) );
        }
    }
}

// ---------------------------------------------------------------------------------------------------------- the crowd

EnemyS World::spawned( float x, float s, EnemyE kind )
{
    EnemyS e;
    e.m_x = x;
    e.m_s = s;
    e.m_kind = kind;
    e.m_wave = uint16_t( m_segment );
    e.m_phase = lot( 0.0f, 6.28f );
    e.m_pace = lot( 0.93f, 1.09f );
    e.m_tier = uint8_t( m_tier + ( lot() < m_elite && kind != EnemyE::BRUTE ? 1 : 0 ) );
    const float hp = float( TierHp[e.m_tier] ) * m_extra;
    switch ( kind )
    {
    case EnemyE::BRUTE: e.m_hp = int( 25.0f * hp ); break;
    case EnemyE::BARREL: e.m_hp = int( 3.0f * hp ); break;
    case EnemyE::SHIELD:
        e.m_hp = int( hp );
        e.m_shield = int( 10.0f * hp );
        e.m_pace = 1.0f;   // the wall stays a wall
        break;
    case EnemyE::RUNNER: e.m_hp = int( 2.0f * hp ); break;
    default: e.m_hp = int( hp ); break;
    }
    m_alive[m_segment]++;
    return e;
}

void World::beginSegment()
{
    const SegmentS &g = m_level.m_column[m_segment];
    m_segmentLeft = g.m_count;
    m_shieldsLeft = g.m_shields;
    auto turn = [&g]( int n, int turns )
    {
        TurnS t;
        t.m_left = n;
        t.m_every = n > 0 ? std::max( 1, g.m_count / std::max( 1, turns ) ) : 0;
        t.m_count = t.m_every / 2;
        return t;
    };
    m_bruteTurn = turn( g.m_brutes, g.m_brutes );
    m_barrelTurn = turn( g.m_barrels, g.m_barrels );
    m_runnerTurn = turn( g.m_runners, ( g.m_runners + RunnerGroup - 1 ) / RunnerGroup );
    m_alive.push_back( 0 );
    // Mean hit points between two tiers: a mix of both. Beyond the last tier everybody grows tougher.
    const float hp = std::max( 1.0f, g.m_hp * m_level.m_hard );
    m_tier = 0;
    while ( m_tier < Tiers - 1 && float( TierHp[m_tier + 1] ) <= hp ) m_tier++;
    m_elite = m_tier == Tiers - 1 ? 0.0f : ( hp - float( TierHp[m_tier] ) ) / float( TierHp[m_tier + 1] - TierHp[m_tier] );
    m_extra = std::max( 1.0f, hp / float( TierHp[Tiers - 1] ) );
    m_nextRow += g.m_gap;
    if ( g.m_boss > 0 )
    {
        BossS b;
        b.m_hp = b.m_maxHp = std::max( 1, int( std::min( 1.0e9f, float( g.m_boss ) * m_level.m_hard ) ) );
        b.m_s = SpawnEdge + m_nextRow + 5.0f;
        b.m_x = lot( -1.5f, 1.5f );
        b.m_wave = uint16_t( m_segment );
        b.m_kind = GiantE( g.m_giant >= 0 ? g.m_giant : int( m_level.m_theme ) );
        m_alive[m_segment]++;
        m_bosses.push_back( b );
    }
}

void World::spawnRow()
{
    const SegmentS &g = m_level.m_column[m_segment];
    const float     s = SpawnEdge + m_nextRow;
    const float     half = LaneHalf - 0.35f;
    if ( m_shieldsLeft > 0 )
    {
        // A wall of shields across the lane goes in front.
        const int row = std::min( m_shieldsLeft, 14 );
        for ( int i = 0; i < row; i++ ) m_enemies.push_back( spawned( ( float( i ) + 0.5f - 0.5f * float( row ) ) * 2.0f * half / 14.0f, s + lot( -0.05f, 0.05f ), EnemyE::SHIELD ) );
        m_shieldsLeft -= row;
        m_nextRow += 0.75f;
        return;
    }
    const int   row = std::max( 1, int( 2.0f * half / g.m_spacing ) );
    const float shift = lot( -0.25f, 0.25f ) * g.m_spacing;
    auto        due = []( TurnS &t )
    {
        if ( t.m_every == 0 || t.m_left <= 0 || ++t.m_count < t.m_every ) return false;
        t.m_count = 0;
        return true;
    };
    for ( int i = 0; i < row && m_segmentLeft > 0; i++ )
    {
        const float x = clamp( -half + ( float( i ) + 0.5f ) * 2.0f * half / float( row ) + shift + lot( -0.1f, 0.1f ) * g.m_spacing, -half, half );
        m_enemies.push_back( spawned( x, s + lot( -0.2f, 0.2f ) * g.m_spacing, EnemyE::PLAIN ) );
        m_segmentLeft--;
        if ( due( m_bruteTurn ) )
        {
            m_bruteTurn.m_left--;
            m_enemies.push_back( spawned( lot( -half + 0.6f, half - 0.6f ), s, EnemyE::BRUTE ) );
        }
        if ( due( m_barrelTurn ) )
        {
            m_barrelTurn.m_left--;
            m_enemies.push_back( spawned( lot( -half + 0.4f, half - 0.4f ), s, EnemyE::BARREL ) );
        }
        if ( due( m_runnerTurn ) )
        {
            const float side = lot() < 0.62f ? -1.0f : 1.0f;
            for ( int k = 0; k < RunnerGroup && m_runnerTurn.m_left > 0; k++, m_runnerTurn.m_left-- )
            {
                EnemyS e = spawned( side * ( half - 0.35f * float( k % 2 ) ), s + 0.45f * float( k ), EnemyE::RUNNER );
                e.m_side = side < 0.0f ? int8_t( -1 ) : int8_t( 1 );
                m_enemies.push_back( e );
            }
        }
    }
    m_nextRow += 0.9f * g.m_spacing;
}

void World::feedColumn( float metres )
{
    m_nextRow -= metres;
    while ( m_nextRow <= 0.0f )
    {
        if ( m_segmentLeft <= 0 && m_shieldsLeft <= 0 )
        {
            if ( m_segmentLeft == 0 ) m_segment++;   // the last one is through
            if ( m_level.m_endless && m_segment >= m_level.m_column.size() )
            {
                // The daily run meets the giant of its world, the endless one all of them in turn.
                SegmentS next = endlessSegment( int( m_segment ), m_level.m_mods );
                if ( !m_level.m_day ) next.m_giant = int( m_segment / 5 ) % Giants;
                m_level.m_column.push_back( next );
            }
            if ( m_segment >= m_level.m_column.size() ) return;
            beginSegment();
            continue;
        }
        if ( m_enemies.size() + 128 > size_t( MaxEnemies ) )
        {
            m_nextRow = 0.4f;
            return;
        }
        spawnRow();
    }
}

void World::buildGrid()
{
    const size_t cells = size_t( Columns * Rows );
    m_cellStart.assign( cells + 1, 0 );
    m_cellOf.resize( m_enemies.size() );
    std::fill( std::begin( m_rowCount ), std::end( m_rowCount ), 0 );
    m_flank = SpawnEdge;
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        const EnemyS &e = m_enemies[i];
        if ( e.m_s >= GridEdge - 0.01f )
        {
            m_cellOf[i] = -1;
            continue;
        }
        const int row = rowOf( e.m_s );
        if ( e.m_kind == EnemyE::RUNNER ) m_flank = std::min( m_flank, e.m_s );
        else m_rowCount[row]++;
        m_cellOf[i] = row * Columns + columnOf( e.m_x );
        m_cellStart[size_t( m_cellOf[i] ) + 1]++;
    }
    for ( size_t c = 0; c < cells; c++ ) m_cellStart[c + 1] += m_cellStart[c];
    m_order.resize( size_t( m_cellStart[cells] ) );
    static thread_local std::vector<int> at;
    at.assign( m_cellStart.begin(), m_cellStart.end() - 1 );
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        if ( m_cellOf[i] >= 0 ) m_order[size_t( at[size_t( m_cellOf[i] )]++ )] = int( i );
    }
}

void World::moveCrowd( float dt )
{
    // The front: where a handful has arrived; the runners do not count.
    int inGrid = 0;
    for ( int n : m_rowCount ) inGrid += n;
    m_front = SpawnEdge;
    if ( inGrid > 0 )
    {
        const int few = std::min( inGrid, 6 );
        int       sum = 0;
        for ( int r = 0; r < Rows; r++ )
        {
            sum += m_rowCount[r];
            if ( sum >= few )
            {
                m_front = float( r ) * Cell - 12.0f;
                break;
            }
        }
    }
    else
    {
        for ( const EnemyS &e : m_enemies ) if ( e.m_kind != EnemyE::RUNNER ) m_front = std::min( m_front, e.m_s );
    }
    for ( const BossS &b : m_bosses ) m_front = std::min( m_front, b.m_s );

    // While its front is far away the column hurries, so a strong squad never waits; a jam before the doors holds it.
    const float ramp = clamp( ( m_time - 12.0f ) / 8.0f, 0.0f, 1.0f );
    float       hurry = 1.0f + 2.4f * ramp * clamp( ( m_front - 26.0f ) / 30.0f, 0.0f, 1.0f );
    if ( m_doors.m_present )
    {
        const int   r0 = rowOf( 82.0f ), r1 = rowOf( 97.0f );
        const float dense = float( m_cellStart[size_t( r1 * Columns )] - m_cellStart[size_t( r0 * Columns )] ) / ( 15.0f * 2.0f * LaneHalf );
        hurry *= clamp( 1.0f - ( dense - 5.5f ) / 3.0f, 0.05f, 1.0f );
    }
    m_hurry += ( hurry - m_hurry ) * ( 1.0f - std::exp( -1.6f * dt ) );
    const float mud = std::pow( 0.93f, float( card( CardE::MUD ) ) );
    const float v = m_state == StateE::WON ? 0.0f : m_level.m_speed * mud * m_hurry;
    const float quick = std::max( RunnerSpeed, 2.4f * m_level.m_speed ) * mud;
    feedColumn( v * dt );

    int   lost[MaxPlayers] = {};
    float lostX[MaxPlayers] = {}, lostS[MaxPlayers] = {};
    for ( size_t i = 0; i < m_enemies.size(); i++ )
    {
        EnemyS &e = m_enemies[i];
        if ( e.m_hp <= 0 ) continue;
        e.m_flash = std::max( 0.0f, e.m_flash - 7.0f * dt );
        if ( m_cellOf.size() <= i || m_cellOf[i] < 0 )
        {
            e.m_s -= v * dt;
            e.m_phase += v * dt * 4.2f;
            continue;
        }
        const float pace = e.m_s < 60.0f ? e.m_pace : 1.0f;
        float       dirX = 0.0f, dirS = -1.0f, own = v;
        const bool  runner = e.m_kind == EnemyE::RUNNER && e.m_s < BreakOut && m_state != StateE::WON;
        if ( runner ) own = std::max( quick, v );
        const bool near = e.m_s < NearZone;
        const SquadS *foe = near && m_state == StateE::RUNNING ? nearest( e.m_x ) : nullptr;
        if ( foe )
        {
            const float t = clamp( ( NearZone - e.m_s ) / 9.0f, 0.0f, 1.0f );
            const float tx = clamp( e.m_x, foe->m_x - foe->m_halfWidth, foe->m_x + foe->m_halfWidth ) - e.m_x;
            const float ts = -0.4f * foe->m_depth - e.m_s;
            const float len = std::max( 0.01f, std::sqrt( tx * tx + ts * ts ) );
            dirX = t * tx / len;
            dirS = -1.0f + t * ( ts / len + 1.0f );
        }
        else if ( runner )
        {
            // Down the left channel among the gates; on the right along the kerb, the barrier fills the channel there.
            const float lane = ( e.m_pace - 0.93f ) / 0.16f;
            const float goal = e.m_side < 0 ? -7.1f - 1.9f * lane : 5.5f + 0.3f * lane;
            dirX = clamp( ( goal - e.m_x ) * 0.6f, -0.8f, 0.8f );
        }
        if ( m_doors.m_present && !runner && e.m_s > DoorAt && e.m_s < DoorAt + 16.0f )
        {
            const float hold = 1.6f * clamp( ( DoorAt + 16.0f - e.m_s ) / 12.0f, 0.0f, 1.0f );
            if ( m_doors.m_left > 0.4f && e.m_x < 0.7f ) dirX += hold;
            if ( m_doors.m_right > 0.4f && e.m_x > -0.7f ) dirX -= hold;
        }

        // Jostling: away from everybody nearer than two radii, slower behind somebody's back.
        float       pushX = 0.0f, pushS = 0.0f, slow = 1.0f;
        const bool  big = e.m_kind == EnemyE::BRUTE;
        const float ri = bodyRadius( e );
        const int   span = big ? 2 : 1;
        const int   cc = m_cellOf[i] % Columns, cr = m_cellOf[i] / Columns;
        for ( int r = std::max( 0, cr - span ); r <= std::min( Rows - 1, cr + span ); r++ )
        {
            const int a = m_cellStart[size_t( r * Columns + std::max( 0, cc - span ) )];
            const int b = m_cellStart[size_t( r * Columns + std::min( Columns - 1, cc + span ) + 1 )];
            for ( int k = a; k < b; k++ )
            {
                const EnemyS &o = m_enemies[size_t( m_order[size_t( k )] )];
                if ( &o == &e || o.m_hp <= 0 ) continue;
                const float dx = e.m_x - o.m_x, ds = e.m_s - o.m_s;
                const float reach = ri + bodyRadius( o );
                const float d2 = dx * dx + ds * ds;
                if ( d2 >= reach * reach ) continue;
                const float d = std::sqrt( d2 ) + 0.001f;
                const float w = ( reach - d ) / d * ( big ? 0.08f : o.m_kind == EnemyE::BRUTE ? 0.9f : 0.5f );
                pushX += dx * w;
                pushS += ds * w;
                if ( ds > 0.6f * d ) slow = std::max( 0.25f, slow - 0.22f );
            }
        }
        for ( const BossS &o : m_bosses )
        {
            const float dx = e.m_x - o.m_x, ds = e.m_s - o.m_s;
            const float reach = o.m_radius * 0.8f + ri;
            const float d2 = dx * dx + ds * ds;
            if ( d2 >= reach * reach || o.m_down > 0.5f ) continue;
            const float d = std::sqrt( d2 ) + 0.001f;
            pushX += dx / d * ( reach - d ) * 0.6f;
            pushS += ds / d * ( reach - d ) * 0.6f;
        }
        if ( runner ) slow = std::max( slow, 0.8f );

        // The squads: who touches a figure stops and scuffles; then both fall, hit point against soldier.
        size_t at = m_squads.size();
        for ( size_t p = 0; p < m_squads.size() && m_state == StateE::RUNNING && e.m_s < 1.6f; p++ )
        {
            const SquadS &q = m_squads[p];
            if ( q.m_count <= 0 || std::fabs( e.m_x - q.m_x ) >= q.m_halfWidth + 1.4f ) continue;
            for ( const FigureS &f : q.m_figures )
            {
                const float dx = e.m_x - f.m_x, ds = e.m_s - f.m_s;
                const float reach = ri + 0.26f * RankScale[f.m_rank] + 0.08f;
                if ( dx * dx + ds * ds < reach * reach )
                {
                    at = p;
                    break;
                }
            }
        }
        const bool touching = at < m_squads.size();
        if ( touching )
        {
            e.m_fight += dt;
            if ( e.m_kind == EnemyE::BARREL )
            {
                damage( e, e.m_hp, true );   // the powder does the rest
                continue;
            }
            if ( e.m_fight >= ContactTime )
            {
                e.m_fight = 0.0f;
                const int d = std::min( e.m_hp, big ? 4 * TierHp[e.m_tier] : e.m_kind == EnemyE::RUNNER ? 2 * TierHp[e.m_tier] : TierHp[e.m_tier] );
                if ( e.m_kind == EnemyE::RUNNER ) m_tally.m_runners++;
                lost[at] += d;
                lostX[at] = e.m_x;
                lostS[at] = e.m_s;
                if ( m_extra > 1.0f && !big ) damage( e, e.m_hp, true );
                else damage( e, d, true );
                if ( e.m_hp <= 0 ) continue;
            }
        }
        const float go = touching ? 0.0f : ( near ? 1.25f : 1.0f ) * pace * slow * own;
        const float old = e.m_x;
        const float maxPush = 3.2f * dt;
        e.m_x += dirX * go * dt + clamp( pushX * 0.45f, -maxPush, maxPush );
        float s = e.m_s + dirS * go * dt + clamp( pushS * 0.45f, -maxPush, maxPush );
        if ( m_doors.m_present && e.m_s >= DoorAt + 0.3f && s < DoorAt + 0.35f && std::fabs( e.m_x ) < LaneHalf - 0.1f
             && ( e.m_x < 0.0f ? m_doors.m_left : m_doors.m_right ) > 0.4f )
        {
            s = DoorAt + 0.35f;
        }
        e.m_s = m_state == StateE::RUNNING ? std::max( s, -11.0f ) : s;
        const float side = e.m_s > NearZone - 1.0f && !runner ? LaneHalf - 0.3f : WallX - 0.35f;
        e.m_x = clamp( e.m_x, -side, side );
        e.m_vx += ( ( e.m_x - old ) / std::max( dt, 0.001f ) - e.m_vx ) * std::min( 1.0f, 6.0f * dt );
        e.m_phase += dt * ( 1.5f + go * ( runner ? 2.6f : 4.0f ) );
    }
    for ( size_t p = 0; p < m_squads.size(); p++ ) lose( m_squads[p], lost[p], lostX[p], lostS[p] );
}

void World::moveBosses( float dt )
{
    const float v = m_state == StateE::WON ? 0.0f : m_level.m_speed * std::pow( 0.93f, float( card( CardE::MUD ) ) ) * m_hurry;
    for ( BossS &b : m_bosses )
    {
        if ( b.m_hp <= 0 ) continue;
        b.m_flash = std::max( 0.0f, b.m_flash - 6.0f * dt );
        b.m_stomp = std::max( 0.0f, b.m_stomp - 2.2f * dt );
        SquadS *q = m_state == StateE::RUNNING ? nearest( b.m_x ) : nullptr;
        const float qx = q ? q->m_x : 0.0f, qw = q ? q->m_halfWidth : 0.3f, qd = q ? q->m_depth : 0.3f;
        if ( q && b.m_s < ThrowFrom )
        {
            b.m_since = std::max( 0.0f, b.m_since ) + dt;
            m_tally.m_giant = std::max( m_tally.m_giant, b.m_since );
            if ( b.m_s > ThrowTo && b.m_down <= 0.0f ) b.m_throw -= dt;
            if ( b.m_throw <= 0.0f ) toss( b );
        }
        if ( b.m_kind == GiantE::SAND ) dive( b, q, dt );
        const float ax = clamp( b.m_x, qx - qw, qx + qw ), as = clamp( b.m_s, -qd, 0.3f );
        const float dx = ax - b.m_x, ds = as - b.m_s, d = std::sqrt( dx * dx + ds * ds );
        if ( q && d < b.m_radius + 0.7f && b.m_down <= 0.0f )
        {
            b.m_stompCool -= dt;
            if ( b.m_stompCool <= 0.0f )
            {
                b.m_stompCool = 1.15f;
                b.m_stomp = 1.0f;
                emit( EventE::BOSS_STOMP, ax, as );
                lose( *q, std::max( 6, q->m_count * 15 / 100 ), ax, as );
            }
            continue;
        }
        b.m_stompCool = std::max( 0.45f, b.m_stompCool - dt );
        float dirX = 0.0f, dirS = -1.0f;
        if ( q && b.m_s < NearZone && d > 0.01f )
        {
            dirX = dx / d;
            dirS = ds / d;
        }
        const float go = ( b.m_s < GridEdge ? 0.9f * v : v ) * ( 1.0f + 0.8f * b.m_down );
        if ( b.m_down > 0.0f ) b.m_x += clamp( b.m_diveX - b.m_x, -3.4f * dt, 3.4f * dt );
        b.m_x += dirX * go * dt;
        b.m_s += dirS * go * dt;
        if ( m_doors.m_present && b.m_s > DoorAt && b.m_s < DoorAt + 14.0f ) b.m_x += ( 0.0f - b.m_x ) * dt;
        if ( b.m_s > NearZone ) b.m_x = clamp( b.m_x, -LaneHalf + b.m_radius, LaneHalf - b.m_radius );
        b.m_phase += dt * ( 0.6f + go * 1.1f );
    }
}

void World::toss( BossS &b )
{
    // At the place where the squad is now: whoever runs is safe.
    b.m_throw = random( 3.8f, 5.0f ) * ( b.m_kind == GiantE::SAND ? 1.3f : 1.0f );
    b.m_throws++;
    const SquadS &aim = m_squads.size() > 1 && m_squads[1].m_count > 0 && ( m_squads[0].m_count <= 0 || random() < 0.5f ) ? m_squads[1] : m_squads[0];
    RockS r;
    r.m_by = b.m_kind;
    r.m_x0 = b.m_x - 1.9f;
    r.m_s0 = b.m_s - 1.0f;
    r.m_x = clamp( aim.m_x + random( -0.5f, 0.5f ), -WallX + 1.2f, WallX - 1.2f );
    r.m_s = -0.3f * std::min( aim.m_depth, 6.0f );
    if ( b.m_kind == GiantE::ICE && b.m_throws % 2 == 1 )
    {
        // Every other throw is for the gates: the yellow ones when they are on their way, else the blue ones.
        const bool yellow = !m_right.empty() && m_right.front().m_maxHp == 0 && m_right.front().m_s < FrostTo;
        r.m_frost = true;
        r.m_x = yellow ? ChannelX : -ChannelX;
        r.m_s = 0.5f * ( FrostFrom + FrostTo );
    }
    m_rocks.push_back( r );
    emit( EventE::BOSS_THROW, r.m_x0, r.m_s0, int( b.m_kind ) );
}

void World::dive( BossS &b, const SquadS *q, float dt )
{
    if ( b.m_dive > 0.0f )
    {
        b.m_dive -= dt;
        if ( b.m_dive <= 0.0f || b.m_s < 13.0f )
        {
            b.m_dive = 0.0f;
            emit( EventE::BOSS_RISE, b.m_x, b.m_s );
        }
    }
    else if ( q && b.m_s < DiveFrom && b.m_s > DiveTo && b.m_throw > 1.2f )
    {
        b.m_diveWait -= dt;
        if ( b.m_diveWait <= 0.0f )
        {
            // Up again on the other side of the lane.
            b.m_diveWait = random( 5.0f, 6.5f );
            b.m_dive = DiveTime;
            b.m_diveX = ( b.m_x > 0.0f ? -1.0f : 1.0f ) * random( 1.6f, LaneHalf - b.m_radius );
            emit( EventE::BOSS_DIVE, b.m_x, b.m_s );
        }
    }
    b.m_down += clamp( ( b.m_dive > 0.0f ? 1.0f : 0.0f ) - b.m_down, -2.4f * dt, 2.4f * dt );
}

void World::freeze( std::vector<GateS> &gates, float x )
{
    // About a third of a second of everybody's fire frees a gate.
    int fire = 0;
    for ( size_t p = 0; p < m_squads.size(); p++ ) fire += int( damagePerSecond( int( p ) ) );
    for ( GateS &g : gates )
    {
        if ( g.m_maxHp > 0 && g.m_hp > 0 ) break;   // what waits behind a barrier stays as it is
        if ( g.m_done || g.m_maxHp > 0 || g.m_s < FrostFrom || g.m_s > FrostTo ) continue;
        g.m_ice = g.m_iceMax = std::max( 6.0f, 0.3f * float( fire ) );
    }
    emit( EventE::FREEZE, x, 0.5f * ( FrostFrom + FrostTo ) );
}

void World::moveFires( float dt )
{
    for ( FireS &f : m_fires )
    {
        f.m_time -= dt;
        f.m_tick -= dt;
        if ( f.m_tick > 0.0f ) continue;
        f.m_tick += 0.25f;
        for ( SquadS &q : m_squads )
        {
            // Some of those in the flames fall, four times a second.
            int under = 0;
            for ( const FigureS &g : q.m_figures ) if ( std::fabs( g.m_x - f.m_x ) < FireHalf + 0.1f && g.m_s > FireFrom ) under += RankValue[g.m_rank];
            if ( under > 0 && q.m_count > 0 ) lose( q, std::max( 1, under * 5 / 100 ), f.m_x, -0.3f * q.m_depth );
        }
        const int c0 = columnOf( f.m_x - FireHalf ), c1 = columnOf( f.m_x + FireHalf ), r0 = rowOf( FireFrom ), r1 = rowOf( FireTo );
        for ( int r = r0; r <= r1; r++ )
        {
            for ( int i = m_cellStart[size_t( r * Columns + c0 )]; i < m_cellStart[size_t( r * Columns + c1 + 1 )]; i++ )
            {
                const size_t at = size_t( m_order[size_t( i )] );
                if ( at >= m_enemies.size() ) continue;
                EnemyS &e = m_enemies[at];
                if ( e.m_hp <= 0 || std::fabs( e.m_x - f.m_x ) > FireHalf || e.m_s > FireTo || e.m_s < FireFrom ) continue;
                if ( damage( e, std::max( 1, TierHp[e.m_tier] / 3 ), true ) ) m_tally.m_burnt++;
            }
        }
    }
    std::erase_if( m_fires, []( const FireS &f ) { return f.m_time <= 0.0f; } );
}

void World::moveRocks( float dt )
{
    for ( RockS &r : m_rocks )
    {
        r.m_time -= dt;
        if ( r.m_time > 0.0f ) continue;
        if ( r.m_frost )
        {
            freeze( r.m_x < 0.0f ? m_left : m_right, r.m_x );
            continue;
        }
        if ( r.m_by == GiantE::FIRE )
        {
            FireS f;
            f.m_x = r.m_x;
            m_fires.push_back( f );
            emit( EventE::FIRE, r.m_x, 0.0f );
            continue;
        }
        emit( EventE::ROCK, r.m_x, r.m_s, int( r.m_by ), RockRadius );
        for ( SquadS &q : m_squads )
        {
            // A third of those under the stone fall.
            int under = 0;
            for ( const FigureS &f : q.m_figures )
            {
                const float dx = f.m_x - r.m_x, ds = f.m_s - r.m_s;
                if ( dx * dx + ds * ds < RockRadius * RockRadius ) under += RankValue[f.m_rank];
            }
            if ( under == 0 || q.m_count <= 0 ) continue;
            m_tally.m_rocks++;
            lose( q, std::max( 1, under * 35 / 100 ), r.m_x, r.m_s );
        }
    }
    std::erase_if( m_rocks, []( const RockS &r ) { return r.m_time <= 0.0f; } );
}

// ------------------------------------------------------------------------------------------------- gates and barriers

GateS World::gateOf( char code, int plus )
{
    GateS g;
    g.m_value = plus;
    switch ( code )
    {
    case '-':
        g.m_kind = GateE::MINUS;
        g.m_value = 5 * plus;
        break;
    case 'x':
        g.m_kind = GateE::TIMES;
        g.m_value = 2;
        break;
    case 'P': g.m_value = 12 * plus; break;
    case '%':
        g.m_kind = GateE::PERCENT;
        g.m_value = 15;
        break;
    case 'r': g.m_kind = GateE::RAPID; break;
    case 'c': g.m_kind = GateE::CHARGE; break;
    case 'S': g.m_kind = GateE::SNIPER; break;
    case 'F': g.m_kind = GateE::FLAMER; break;
    case 'M': g.m_kind = GateE::MEDIC; break;
    case '.':   // a gap: a gate nobody sees
        g.m_done = true;
        g.m_value = 0;
        break;
    default: break;
    }
    g.m_base = g.m_value;
    return g;
}

void World::feedLeft()
{
    float end = 24.0f - LeftSpacing;
    if ( !m_left.empty() ) end = m_left.back().m_s;
    if ( m_pattern.empty() ) return;
    bool fresh = false;
    while ( end < SpawnEdge )
    {
        end += LeftSpacing;
        const int  plus = m_level.m_leftValue + int( m_level.m_leftRamp * float( m_leftIndex ) / 10.0f );
        const auto code = m_pattern[m_leftIndex % m_pattern.size()];
        GateS      g = gateOf( code.first, plus );
        g.m_s = end;
        g.m_half = code.second ? 1 : 0;
        m_left.push_back( g );
        if ( code.second )
        {
            g = gateOf( code.second, plus );
            g.m_s = end;
            g.m_half = 2;
            m_left.push_back( g );
        }
        m_leftIndex++;
        fresh = true;
    }
    if ( fresh && card( CardE::SUPPLY ) ) reprice();
}

void World::feedRight()
{
    bool fresh = false;
    while ( m_rightEnd < SpawnEdge )
    {
        if ( m_level.m_endless && m_rightIndex >= m_level.m_right.size() )
        {
            m_level.m_right.push_back( endlessBarrier( int( m_rightIndex ) ) );
        }
        if ( m_rightIndex >= m_level.m_right.size() ) break;
        const BarrierS &b = m_level.m_right[m_rightIndex++];
        GateS           g;
        m_rightEnd += 6.0f;
        g.m_s = m_rightEnd;
        g.m_hp = g.m_maxHp = b.m_hp;
        m_right.push_back( g );
        m_rightEnd += 0.6f;
        for ( int i = 0; i < b.m_gates; i++ )
        {
            m_rightEnd += RightSpacing;
            GateS o = gateOf( '+', b.m_value );
            o.m_s = m_rightEnd;
            const bool pair = b.m_last && i == b.m_gates - 1;
            if ( pair ) o.m_half = 1;
            m_right.push_back( o );
            if ( !pair ) continue;
            o = gateOf( b.m_last, b.m_value );
            o.m_s = m_rightEnd;
            o.m_half = 2;
            m_right.push_back( o );
        }
        fresh = true;
    }
    if ( fresh && card( CardE::BOUNTY ) ) reprice();
}

void World::takeGate( GateS &g, float x, SquadS &q )
{
    g.m_done = true;
    m_tally.m_gates++;
    const int before = count();
    bool      plain = true;   // the change is what the head count gained
    auto      raise = [&]( int percent )
    {
        for ( SquadS &o : m_squads )
        {
            if ( o.m_count <= 0 ) continue;
            o.m_count = std::min( o.m_count + std::max( 1, int( int64_t( o.m_count ) * percent / 100 ) ), 999999 );
            syncFigures( o, &o == &q ? x : o.m_x, 0.3f );
        }
    };
    auto fine = [&]( int n )
    {
        q.m_count -= std::min( n, q.m_count - 1 );
        syncFigures( q, x, 0.3f );
    };
    switch ( g.m_kind )
    {
    case GateE::PLUS:
        gain( q, g.m_value, x );
        g.m_value = m_squads.size() > 1 ? g.m_value : count() - before;
        plain = false;
        break;
    case GateE::TIMES: raise( 100 * ( g.m_value - 1 ) ); break;
    case GateE::PERCENT: raise( g.m_value ); break;
    case GateE::MINUS: fine( g.m_value ); break;
    case GateE::RAPID:
        m_rapid = std::min( 14.0f, m_rapid + 7.0f * ( 1.0f + 0.4f * float( card( CardE::RAPID ) ) ) );
        break;
    case GateE::CHARGE:
        if ( chargeWorth( g ) >= 0 ) gain( q, chargeWorth( g ), x );
        else fine( -chargeWorth( g ) );
        break;
    case GateE::SNIPER:
    case GateE::FLAMER:
    case GateE::MEDIC:
        // No room for another one: he brings friends instead.
        if ( !hire( TradeE( int( g.m_kind ) - int( GateE::SNIPER ) ), int( &q - m_squads.data() ) ) ) raise( 10 );
        break;
    }
    if ( plain ) g.m_value = count() - before;
    m_best = std::max( m_best, count() );
    emit( EventE::GATE, x, 0.3f, g.m_value, 0.0f, g.m_kind );
}

void World::moveGates( float dt )
{
    // Which squad stands where the gate passes; of a pair only one half counts.
    auto pass = [&]( std::vector<GateS> &all, size_t i, float side )
    {
        GateS &g = all[i];
        if ( g.m_done || g.m_maxHp > 0 || g.m_s >= 0.3f || g.m_s <= -0.8f ) return;
        for ( SquadS &q : m_squads )
        {
            const float out = side * q.m_x;
            if ( q.m_count <= 0 || out < ChannelX - ( g.m_half ? 2.75f : TakeReach ) ) continue;
            if ( g.m_half && ( out > PairSplit ? 1 : 2 ) != g.m_half ) continue;
            if ( g.m_ice > 0.0f )
            {
                // Frozen: the ice breaks, and that was it.
                g.m_done = true;
                emit( EventE::ICED, side * ( g.m_half == 0 ? ChannelX : g.m_half == 1 ? PairOuterX : PairInnerX ), 0.3f );
            }
            else takeGate( g, side * ( g.m_half == 0 ? ChannelX : g.m_half == 1 ? PairOuterX : PairInnerX ), q );
            if ( g.m_half == 1 ) all[i + 1].m_done = true;
            if ( g.m_half == 2 ) all[i - 1].m_done = true;
            return;
        }
    };
    // Flamethrowers thaw what comes near them.
    auto thaw = [&]( GateS &g, float side )
    {
        if ( g.m_ice <= 0.0f || g.m_done || g.m_s > FlameReach ) return;
        for ( const SquadS &q : m_squads )
        {
            const int n = q.m_count > 0 && side * q.m_x > ChannelX - TakeReach ? q.trade( TradeE::FLAMER ) : 0;
            if ( n > 0 ) g.m_ice -= dt * 1.5f * float( n ) * g.m_iceMax;
        }
        if ( g.m_ice > 0.0f ) return;
        m_tally.m_thawed++;
        emit( EventE::THAW, side * ChannelX, g.m_s );
    };
    for ( GateS &g : m_left )
    {
        g.m_s -= LeftFlow * dt;
        g.m_shake = std::max( 0.0f, g.m_shake - 8.0f * dt );
        thaw( g, -1.0f );
    }
    for ( size_t i = 0; i < m_left.size() && m_left[i].m_s < 0.3f; i++ ) pass( m_left, i, -1.0f );
    feedLeft();

    // On the right everything behind the front barrier waits; what lies before it runs to the squad.
    float  flow = RightFlow * dt;
    bool   held = false;
    size_t before = m_right.size();   // the gates before the front barrier
    for ( size_t i = 0; i < m_right.size(); i++ )
    {
        GateS &g = m_right[i];
        g.m_shake = std::max( 0.0f, g.m_shake - 8.0f * dt );
        if ( !held && g.m_hp > 0 )
        {
            held = true;
            before = i;
            flow = std::min( flow, std::max( 0.0f, g.m_s - BarrierAt ) );
        }
        g.m_s -= flow;
        if ( !held ) thaw( g, 1.0f );
    }
    for ( size_t i = 0; i < before && m_right[i].m_s < 0.3f; i++ ) pass( m_right, i, 1.0f );
    m_rightEnd -= flow;
    feedRight();
}

void World::moveDoors( float dt )
{
    if ( !m_doors.m_present ) return;
    const float before = m_doors.m_time;
    m_doors.m_time = std::fmod( m_doors.m_time + dt, 10.0f );
    const float t = m_doors.m_time;
    const float left = t < 4.0f ? 1.0f : 0.0f, right = t >= 5.0f && t < 9.0f ? 1.0f : 0.0f;
    m_doors.m_left += clamp( left - m_doors.m_left, -2.5f * dt, 2.5f * dt );
    m_doors.m_right += clamp( right - m_doors.m_right, -2.5f * dt, 2.5f * dt );
    for ( float edge : { 4.0f, 5.0f, 9.0f } )
    {
        if ( before < edge && t >= edge ) emit( EventE::DOOR, edge < 4.5f ? -2.7f : 2.7f, DoorAt );
    }
    if ( t < before ) emit( EventE::DOOR, -2.7f, DoorAt );
}

} // namespace adinfantry
