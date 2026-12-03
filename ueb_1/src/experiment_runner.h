#ifndef EXPERIMENT_RUNNER_H
#define EXPERIMENT_RUNNER_H

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

// Runs every registered variant for every thread count several times,
// measures the wall-clock time of each run, checks the result against
// threads * iterations and prints a short summary at the end.
// Nothing is printed while measuring.
class ExperimentRunner
{
public:
    // a variant gets (threads, iterations) and returns the final counter value
    using Variant = std::function<long long( int, int )>;

    ExperimentRunner( int repetitions, int iterations, std::vector<int> threadCounts )
        : repetitions( repetitions ), iterations( iterations ), threadCounts( std::move( threadCounts ) )
    {
    }

    // timingMeaningful = false marks variants whose runtime is no valid comparison (unprotected)
    void addVariant( const std::string &name, Variant variant, bool timingMeaningful = true )
    {
        variants.push_back( { name, std::move( variant ), timingMeaningful } );
    }

    void run()
    {
        results.clear();

        for ( size_t i = 0; i < variants.size(); ++i )
        {
            for ( int threads : threadCounts )
            {
                Result r;
                r.variant = i;
                r.threads = threads;
                r.expected = static_cast<long long>( threads ) * iterations;

                for ( int rep = 0; rep < repetitions; ++rep )
                {
                    auto start = std::chrono::steady_clock::now();
                    long long value = variants[i].run( threads, iterations );
                    auto end = std::chrono::steady_clock::now();

                    r.timesMs.push_back( std::chrono::duration<double, std::milli>( end - start ).count() );
                    if ( value == r.expected )
                        r.correctRuns++;
                    else
                        r.wrongValues.push_back( value );
                }

                results.push_back( r );
            }
        }
    }

    void report( std::ostream &out = std::cout ) const
    {
        out << "\nIterations per thread: " << iterations << ", repetitions: " << repetitions << "\n\n";
        out << std::left << std::setw( 14 ) << "variant"
            << std::right << std::setw( 8 ) << "threads"
            << std::setw( 10 ) << "correct"
            << std::setw( 13 ) << "median[ms]"
            << std::setw( 11 ) << "min[ms]"
            << std::setw( 11 ) << "max[ms]"
            << "  worst value / expected\n";

        out << std::fixed << std::setprecision( 3 );
        for ( const Result &r : results )
        {
            std::vector<double> sorted = r.timesMs;
            std::sort( sorted.begin(), sorted.end() );

            out << std::left << std::setw( 14 ) << variants[r.variant].name
                << std::right << std::setw( 8 ) << r.threads
                << std::setw( 10 ) << ( std::to_string( r.correctRuns ) + "/" + std::to_string( repetitions ) )
                << std::setw( 13 ) << median( sorted )
                << std::setw( 11 ) << sorted.front()
                << std::setw( 11 ) << sorted.back();

            if ( !r.wrongValues.empty() )
            {
                long long worst = *std::min_element( r.wrongValues.begin(), r.wrongValues.end() );
                out << "  " << worst << " / " << r.expected;
            }
            if ( !variants[r.variant].timingMeaningful )
                out << "  (timing not comparable)";
            out << "\n";
        }
    }

    // writes the same summary as report() into a file, creating its folder if needed
    bool writeReport( const std::filesystem::path &file ) const
    {
        if ( file.has_parent_path() )
            std::filesystem::create_directories( file.parent_path() );

        std::ofstream out( file );
        report( out );
        return static_cast<bool>( out );
    }

private:
    struct VariantEntry
    {
        std::string name;
        Variant run;
        bool timingMeaningful;
    };

    struct Result
    {
        size_t variant = 0;  // index into variants
        int threads = 0;
        long long expected = 0;
        int correctRuns = 0;
        std::vector<double> timesMs;
        std::vector<long long> wrongValues;
    };

    static double median( const std::vector<double> &sorted )
    {
        size_t n = sorted.size();
        return n % 2 == 1 ? sorted[n / 2] : ( sorted[n / 2 - 1] + sorted[n / 2] ) / 2.0;
    }

    int repetitions;
    int iterations;
    std::vector<int> threadCounts;
    std::vector<VariantEntry> variants;
    std::vector<Result> results;
};

#endif
