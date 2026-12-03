#!/usr/bin/env bash
# Build the kacchiOS web demo into deploy/dist and publish it to S3 + CloudFront.
# Usage: deploy/deploy.sh build | publish | all      (build src/kernel.elf first: cd src && make)
# Custom domain (once): DOMAIN=kacchios.example.com CERT_ARN=<us-east-1 ACM arn> deploy/deploy.sh publish
set -euo pipefail
cd "$(dirname "$0")"
export AWS_PAGER=""
STACK=kacchios-demo
REGION=${AWS_REGION:-ap-south-1}
V86_COMMIT=3d290f2   # npm v86 0.5.494 was built from this commit; its BIOS files must match

build() {
  [ -f ../src/kernel.elf ] || { echo "missing src/kernel.elf: run 'make' in src/ first" >&2; exit 1; }
  npm ci --no-fund --no-audit
  npm audit --audit-level=low
  rm -rf dist && mkdir -p dist/vendor
  cp site/* ../src/kernel.elf dist/
  cp node_modules/v86/build/libv86.js node_modules/v86/build/v86.wasm \
     node_modules/@xterm/xterm/lib/xterm.js node_modules/@xterm/xterm/css/xterm.css dist/vendor/
  for f in seabios.bin vgabios.bin; do
    curl -fsSL -o "dist/vendor/$f" "https://raw.githubusercontent.com/copy/v86/$V86_COMMIT/bios/$f"
  done
  sha256sum -c bios.sha256   # refuse tampered BIOS downloads
}

publish() {
  # Unset DOMAIN/CERT_ARN keep the stack's current values (kacchios.aniruddha81.tech is set this way).
  local params=()
  [ -n "${DOMAIN:-}" ] && params=(--parameter-overrides "DomainName=$DOMAIN" "CertificateArn=$CERT_ARN")
  aws cloudformation deploy --region "$REGION" --stack-name "$STACK" --template-file stack.yaml --no-fail-on-empty-changeset "${params[@]}"
  out() { aws cloudformation describe-stacks --region "$REGION" --stack-name "$STACK" \
            --query "Stacks[0].Outputs[?OutputKey=='$1'].OutputValue" --output text; }
  local bucket dist
  bucket=$(out BucketName); dist=$(out DistributionId)
  # Excluded files are not touched by --delete; the binaries get explicit content types.
  aws s3 sync dist "s3://$bucket" --delete --cache-control max-age=300 --exclude '*.wasm' --exclude '*.elf' --exclude '*.bin'
  aws s3 sync dist "s3://$bucket" --cache-control max-age=300 --exclude '*' --include '*.wasm' --content-type application/wasm
  aws s3 sync dist "s3://$bucket" --cache-control max-age=300 --exclude '*' --include '*.elf' --include '*.bin' --content-type application/octet-stream
  aws cloudfront create-invalidation --distribution-id "$dist" --paths '/*' --query Invalidation.Id --output text
  echo "Live at: $(out Url)"
}

case "${1:-all}" in
  build) build ;;
  publish) publish ;;
  all) build; publish ;;
  *) echo "usage: $0 build|publish|all" >&2; exit 2 ;;
esac
